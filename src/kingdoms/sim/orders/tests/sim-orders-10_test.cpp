// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// VTOL unload, evade, and seek-attack orders.

#include "oa/kingdoms/sim/orders.hpp"

#include "oa/test/check.hpp"

#include <algorithm>
#include <cstdint>
#include <initializer_list>
#include <csignal>
#include <cstdlib>
#include <cstdio>
#include <cstring>
#include <string_view>

#ifndef _WIN32
#include <sys/wait.h>
#include <unistd.h>
#endif

using oa::kingdoms::KingdomsGame;
using oa::kingdoms::KingdomsPlayer;
using oa::kingdoms::KingdomsUnit;
using oa::kingdoms::KingdomsUnitDef;
using oa::kingdoms::KingdomsWeapon;
namespace orders = oa::kingdoms::sim::orders;
using orders::GroundSearch;
using orders::sim_push_ground_unit;
using oa::kingdoms::sim::orders::FlightGoal;
using oa::kingdoms::sim::orders::FlightHooks;
using oa::kingdoms::sim::orders::KingdomsOrder;
using oa::kingdoms::sim::orders::FlightPos;
using oa::kingdoms::sim::orders::FlightStore;
using oa::kingdoms::sim::orders::sim_order_vtol_evade;
using oa::kingdoms::sim::orders::sim_order_vtol_seek_attack;
using oa::kingdoms::sim::orders::sim_order_vtol_unload;

namespace {

constexpr uint32_t k_alive = 0x01000000u;
constexpr uint32_t k_armed = 0x08000000u;
constexpr uint32_t k_fire = 0x000c0000u;
constexpr uint32_t k_select = 0xc0000000u;
constexpr uint32_t k_dropped = 0x1000u;
constexpr uint32_t k_fly = 0x800u;
constexpr uint32_t k_weapons = 0x10000u;
constexpr uint32_t k_attached = 4u;
constexpr uint32_t k_command = 0x20000u;
constexpr uint32_t k_span_bit = 0x08000000u;
/// Combat credits slot three. Order token four refers to a different unit.
constexpr uint32_t k_attacker_credit = 4;

// clang-format off
// Reference cases, generated: set mzxgsmrmyg, 6 cases. Do not edit by hand.
enum GroundBuffer : int8_t { ground_visitor, ground_seat, ground_other, ground_candidate, ground_kind, ground_list, ground_slots };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct GroundRef {
    int8_t buffer{};
    int64_t offset{};
};
struct GroundCase {
    const char* name{};
    GroundRef collector{};
    GroundRef unit{};
    GroundRef visitor_owner{};
    GroundRef visitor_units{};
    GroundRef visitor_excluded{};
    uint8_t seat_index{};
    uint8_t other_ally{};
    GroundRef candidate_owner{};
    GroundRef candidate_definition{};
    uint32_t candidate_flags{};
    uint32_t kind_traits{};
    /// Index into ground_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into ground_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr GroundCase ground_cases[] = {
    {"append", {ground_visitor, 0}, {ground_candidate, 0}, {ground_seat, 0}, {ground_list, 0}, {-1, 0}, 2u, 128u, {ground_other, 0}, {ground_kind, 0}, 16777216u, 0u, 0, 10, 0, 2},
    {"dead", {ground_visitor, 0}, {ground_candidate, 0}, {ground_seat, 0}, {ground_list, 0}, {-1, 0}, 2u, 1u, {ground_other, 0}, {ground_kind, 0}, 0u, 0u, 10, 0, 2, 0},
    {"held", {ground_visitor, 0}, {ground_candidate, 0}, {ground_seat, 0}, {ground_list, 0}, {-1, 0}, 2u, 1u, {ground_other, 0}, {ground_kind, 0}, 16781312u, 0u, 10, 0, 2, 0},
    {"enemy", {ground_visitor, 0}, {ground_candidate, 0}, {ground_seat, 0}, {ground_list, 0}, {-1, 0}, 2u, 0u, {ground_other, 0}, {ground_kind, 0}, 16777216u, 0u, 10, 0, 2, 0},
    {"flying", {ground_visitor, 0}, {ground_candidate, 0}, {ground_seat, 0}, {ground_list, 0}, {-1, 0}, 2u, 1u, {ground_other, 0}, {ground_kind, 0}, 16777216u, 2048u, 10, 0, 2, 0},
    {"self", {ground_visitor, 0}, {ground_candidate, 0}, {ground_seat, 0}, {ground_list, 0}, {ground_candidate, 0}, 2u, 1u, {ground_other, 0}, {ground_kind, 0}, 16777216u, 0u, 10, 0, 2, 0},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct GroundChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr GroundChange ground_changes[] = {
    {ground_list, 5, 0x1b},
    {ground_list, 7, 0x38},
    {ground_list, 8, 0x04},
    {ground_list, 9, 0x1b},
    {ground_list, 11, 0x38},
    {ground_list, 12, 0x04},
    {ground_list, 13, 0x1b},
    {ground_list, 15, 0x38},
    {ground_slots, 1, 0x15},
    {ground_slots, 3, 0x38},
};
enum GroundCalled : uint8_t { ground_calls_allocate, ground_calls_release };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct GroundCall {
    GroundCalled called{};
    uint8_t argument_count{};
    GroundRef arguments[1]{};
    GroundRef result{};
};
inline constexpr GroundCall ground_calls[] = {
    {ground_calls_allocate, 1, {{-1, 4}}, {ground_slots, 0}},
    {ground_calls_release, 1, {{-1, 0}}, {-1, 0}},
};
// End of reference cases mzxgsmrmyg.

// Reference cases, generated: set kjtxxgrgkv, 17 cases. Do not edit by hand.
enum UnloadBuffer : int8_t { unload_craft, unload_cargo, unload_credit, unload_other, unload_dead, unload_order, unload_next, unload_follow, unload_storage, unload_visits, unload_scripts, unload_seat, unload_enemy, unload_weapon, unload_bits, unload_definition, unload_match };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct UnloadRef {
    int8_t buffer{};
    int64_t offset{};
};
struct UnloadCase {
    const char* name{};
    UnloadRef unit{};
    UnloadRef piece{};
    uint32_t reason{};
    uint32_t craft_flags{};
    int8_t craft_stage{};
    int32_t craft_altitude{};
    int32_t craft_position[3]{};
    UnloadRef craft_owner{};
    UnloadRef craft_definition{};
    UnloadRef craft_weapon0{};
    UnloadRef craft_weapon1{};
    UnloadRef craft_weapon2{};
    UnloadRef cargo_credit{};
    UnloadRef cargo_node{};
    uint32_t cargo_flags{};
    uint32_t credit_flags{};
    UnloadRef credit_owner{};
    uint32_t other_flags{};
    uint8_t order_state{};
    uint32_t order_marks{};
    int32_t order_extra{};
    int32_t order_limit{};
    UnloadRef order_next{};
    int32_t order_goal[3]{};
    uint32_t order_pieces{};
    UnloadRef order_target{};
    uint32_t next_marks{};
    uint8_t follow_kind{};
    UnloadRef follow_target{};
    UnloadRef visits_first{};
    UnloadRef definition_a{};
    UnloadRef definition_b{};
    UnloadRef definition_c{};
    UnloadRef definition_excluded{};
    UnloadRef first{};
    UnloadRef end{};
    UnloadRef game{};
    uint32_t seed{};
    int32_t result{};
    bool seed_written{};
    uint32_t seed_after{};
    /// Index into unload_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into unload_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr UnloadCase unload_cases[] = {
    {"guard", {unload_craft, 0}, {unload_order, 0}, 8u, 16777216u, 0, 0, {1000, 20, 2000}, {unload_seat, 0}, {unload_definition, 0}, {unload_weapon, 0}, {unload_weapon, 0}, {unload_weapon, 0}, {-1, 0}, {-1, 0}, 16777216u, 16777216u, {unload_enemy, 0}, 16777216u, 2u, 0u, 0, 0, {-1, 0}, {10, 11, 12}, 4u, {unload_cargo, 0}, 0u, 0u, {unload_other, 0}, {unload_other, 0}, {unload_bits, 0}, {unload_bits, 0}, {unload_bits, 0}, {unload_bits, 0}, {unload_scripts, 0}, {unload_scripts, 775}, {unload_match, 0}, 1u, 5, false, 0, 0, 1, 0, 9},
    {"next guard", {unload_craft, 0}, {unload_order, 0}, 8u, 16777216u, 0, 0, {1000, 20, 2000}, {unload_seat, 0}, {unload_definition, 0}, {unload_weapon, 0}, {unload_weapon, 0}, {unload_weapon, 0}, {-1, 0}, {-1, 0}, 16777216u, 16777216u, {unload_enemy, 0}, 16777216u, 2u, 0u, 0, 0, {unload_next, 0}, {10, 11, 12}, 4u, {unload_cargo, 0}, 0u, 0u, {unload_other, 0}, {unload_other, 0}, {unload_bits, 0}, {unload_bits, 0}, {unload_bits, 0}, {unload_bits, 0}, {unload_scripts, 0}, {unload_scripts, 775}, {unload_match, 0}, 1u, 5, false, 0, 1, 0, 9, 0},
    {"ceiling", {unload_craft, 0}, {unload_order, 0}, 0u, 16777216u, 0, 50, {12517376, 40, 54591488}, {unload_seat, 0}, {unload_definition, 0}, {unload_weapon, 0}, {unload_weapon, 0}, {unload_weapon, 0}, {-1, 0}, {-1, 0}, 16777216u, 16777216u, {unload_enemy, 0}, 16777216u, 2u, 0u, 0, 0, {-1, 0}, {10, 11, 12}, 4u, {unload_cargo, 0}, 0u, 0u, {unload_other, 0}, {unload_other, 0}, {unload_bits, 0}, {unload_bits, 0}, {unload_bits, 0}, {unload_bits, 0}, {unload_scripts, 0}, {unload_scripts, 775}, {unload_match, 0}, 1u, 2, false, 0, 1, 1, 9, 4},
    {"near edge", {unload_craft, 0}, {unload_order, 0}, 0u, 16777216u, 0, 50, {12582911, 40, 54525953}, {unload_seat, 0}, {unload_definition, 0}, {unload_weapon, 0}, {unload_weapon, 0}, {unload_weapon, 0}, {-1, 0}, {-1, 0}, 16777216u, 16777216u, {unload_enemy, 0}, 16777216u, 2u, 0u, 0, 0, {-1, 0}, {10, 11, 12}, 4u, {unload_cargo, 0}, 0u, 0u, {unload_other, 0}, {unload_other, 0}, {unload_bits, 0}, {unload_bits, 0}, {unload_bits, 0}, {unload_bits, 0}, {unload_scripts, 0}, {unload_scripts, 775}, {unload_match, 0}, 1u, 2, false, 0, 2, 1, 13, 4},
    {"credit", {unload_craft, 0}, {unload_order, 0}, 16u, 17563648u, 0, 0, {1000, 20, 2000}, {unload_seat, 0}, {unload_definition, 0}, {unload_weapon, 0}, {unload_weapon, 0}, {unload_weapon, 0}, {unload_credit, 0}, {-1, 0}, 16777216u, 16777216u, {unload_enemy, 0}, 16777216u, 2u, 0u, 0, 0, {-1, 0}, {10, 11, 12}, 4u, {unload_cargo, 0}, 0u, 0u, {unload_other, 0}, {unload_other, 0}, {unload_bits, 0}, {unload_bits, 0}, {unload_bits, 0}, {unload_bits, 0}, {unload_scripts, 0}, {unload_scripts, 775}, {unload_match, 0}, 1u, 2, false, 0, 3, 2, 17, 16},
    {"hold fire", {unload_craft, 0}, {unload_order, 0}, 16u, 16777216u, 0, 0, {1000, 20, 2000}, {unload_seat, 0}, {unload_definition, 0}, {unload_weapon, 0}, {unload_weapon, 0}, {unload_weapon, 0}, {unload_credit, 0}, {-1, 0}, 16777216u, 16777216u, {unload_enemy, 0}, 16777216u, 2u, 0u, 0, 0, {-1, 0}, {10, 11, 12}, 4u, {unload_cargo, 0}, 0u, 0u, {unload_other, 0}, {unload_other, 0}, {unload_bits, 0}, {unload_bits, 0}, {unload_bits, 0}, {unload_bits, 0}, {unload_scripts, 0}, {unload_scripts, 775}, {unload_match, 0}, 1u, 2, false, 0, 5, 2, 33, 9},
    {"not ready", {unload_craft, 0}, {unload_order, 0}, 0u, 16777216u, 0, 0, {1000, 20, 2000}, {unload_seat, 0}, {unload_definition, 0}, {unload_weapon, 0}, {unload_weapon, 0}, {unload_weapon, 0}, {-1, 0}, {unload_follow, 0}, 16777216u, 16777216u, {unload_enemy, 0}, 16777216u, 2u, 0u, 0, 0, {-1, 0}, {10, 11, 12}, 4u, {unload_cargo, 0}, 0u, 18u, {unload_other, 0}, {unload_other, 0}, {unload_bits, 0}, {unload_bits, 0}, {unload_bits, 0}, {unload_bits, 0}, {unload_scripts, 0}, {unload_scripts, 775}, {unload_match, 0}, 1u, 2, false, 0, 7, 2, 42, 8},
    {"builder", {unload_craft, 0}, {unload_order, 0}, 0u, 16777216u, 0, 0, {1000, 20, 2000}, {unload_seat, 0}, {unload_definition, 0}, {unload_weapon, 0}, {unload_weapon, 0}, {unload_weapon, 0}, {-1, 0}, {unload_follow, 0}, 16777216u, 16777216u, {unload_enemy, 0}, 16777216u, 2u, 0u, 0, 0, {-1, 0}, {10, 11, 12}, 4u, {unload_cargo, 0}, 0u, 18u, {unload_other, 0}, {unload_other, 0}, {unload_bits, 0}, {unload_bits, 0}, {unload_bits, 0}, {unload_bits, 0}, {unload_scripts, 0}, {unload_scripts, 775}, {unload_match, 0}, 1u, 3, false, 0, 9, 2, 50, 32},
    {"absent help", {unload_craft, 0}, {unload_order, 0}, 0u, 16777216u, 0, 0, {1000, 20, 2000}, {unload_seat, 0}, {unload_definition, 0}, {unload_weapon, 0}, {unload_weapon, 0}, {unload_weapon, 0}, {-1, 0}, {unload_follow, 0}, 16777216u, 16777216u, {unload_enemy, 0}, 16777216u, 2u, 0u, 0, 0, {-1, 0}, {10, 11, 12}, 4u, {unload_cargo, 0}, 0u, 18u, {unload_other, 0}, {unload_other, 0}, {unload_bits, 0}, {unload_bits, 0}, {unload_bits, 0}, {unload_bits, 0}, {unload_scripts, 0}, {unload_scripts, 775}, {unload_match, 0}, 1u, 2, false, 0, 11, 2, 82, 34},
    {"repair", {unload_craft, 0}, {unload_order, 0}, 0u, 16777216u, 0, 0, {1000, 20, 2000}, {unload_seat, 0}, {unload_definition, 0}, {unload_weapon, 0}, {unload_weapon, 0}, {unload_weapon, 0}, {-1, 0}, {unload_follow, 0}, 16777216u, 16777216u, {unload_enemy, 0}, 16777216u, 2u, 0u, 0, 0, {-1, 0}, {10, 11, 12}, 4u, {unload_cargo, 0}, 0u, 14u, {unload_other, 0}, {unload_other, 0}, {unload_bits, 0}, {unload_bits, 0}, {unload_bits, 0}, {unload_bits, 0}, {unload_scripts, 0}, {unload_scripts, 775}, {unload_match, 0}, 1u, 3, false, 0, 13, 2, 116, 56},
    {"unarmed", {unload_craft, 0}, {unload_order, 0}, 1024u, 16777216u, 0, 0, {1000, 20, 2000}, {unload_seat, 0}, {unload_definition, 0}, {unload_weapon, 0}, {unload_weapon, 0}, {unload_weapon, 0}, {-1, 0}, {-1, 0}, 16777216u, 16777216u, {unload_enemy, 0}, 16777216u, 2u, 0u, 0, 0, {-1, 0}, {10, 11, 12}, 4u, {unload_cargo, 0}, 0u, 0u, {unload_other, 0}, {unload_other, 0}, {unload_bits, 0}, {unload_bits, 0}, {unload_bits, 0}, {unload_bits, 0}, {unload_scripts, 0}, {unload_scripts, 775}, {unload_match, 0}, 8192u, 2, true, 137682944u, 15, 5, 172, 8},
    {"armed", {unload_craft, 0}, {unload_order, 0}, 0u, 150994944u, 0, 0, {1000, 20, 2000}, {unload_seat, 0}, {unload_definition, 0}, {unload_weapon, 0}, {unload_weapon, 0}, {unload_weapon, 0}, {-1, 0}, {-1, 0}, 16777216u, 16777216u, {unload_enemy, 0}, 16777216u, 2u, 0u, 0, 0, {-1, 0}, {10, 11, 12}, 4u, {unload_cargo, 0}, 0u, 0u, {unload_other, 0}, {unload_other, 0}, {unload_bits, 0}, {unload_bits, 0}, {unload_bits, 0}, {unload_bits, 0}, {unload_scripts, 0}, {unload_scripts, 775}, {unload_match, 0}, 1u, 2, false, 0, 20, 2, 180, 9},
    {"departure", {unload_craft, 0}, {unload_order, 0}, 0u, 16777216u, 0, 0, {1000, 20, 2000}, {unload_seat, 0}, {unload_definition, 0}, {unload_weapon, 0}, {unload_weapon, 0}, {unload_weapon, 0}, {-1, 0}, {-1, 0}, 16777216u, 16777216u, {unload_enemy, 0}, 16777216u, 0u, 0u, 0, 0, {-1, 0}, {71, 0, 0}, 4u, {unload_cargo, 0}, 0u, 0u, {unload_other, 0}, {unload_other, 0}, {unload_bits, 0}, {unload_bits, 0}, {unload_bits, 0}, {unload_bits, 0}, {unload_scripts, 0}, {unload_scripts, 775}, {unload_match, 0}, 12345u, 1, true, 207482415u, 22, 6, 189, 2},
    {"follow", {unload_craft, 0}, {unload_order, 0}, 0u, 16777216u, 0, 0, {1000, 20, 2000}, {unload_seat, 0}, {unload_definition, 0}, {unload_weapon, 0}, {unload_weapon, 0}, {unload_weapon, 0}, {-1, 0}, {-1, 0}, 16777216u, 16777216u, {unload_enemy, 0}, 16777216u, 2u, 0u, 0, 0, {-1, 0}, {10, 11, 12}, 4u, {unload_cargo, 0}, 0u, 0u, {unload_other, 0}, {unload_other, 0}, {unload_bits, 0}, {unload_bits, 0}, {unload_bits, 0}, {unload_bits, 0}, {unload_scripts, 0}, {unload_scripts, 775}, {unload_match, 0}, 1u, 3, false, 0, 28, 2, 191, 7},
    {"drop squad", {unload_craft, 0}, {unload_order, 0}, 0u, 16777216u, 0, 0, {1000, 20, 2000}, {unload_seat, 0}, {unload_definition, 0}, {unload_weapon, 0}, {unload_weapon, 0}, {unload_weapon, 0}, {-1, 0}, {-1, 0}, 16777216u, 16777216u, {unload_enemy, 0}, 16777216u, 2u, 134217728u, 0, 0, {-1, 0}, {10, 11, 12}, 4u, {unload_cargo, 0}, 0u, 0u, {unload_other, 0}, {unload_other, 0}, {unload_bits, 0}, {unload_bits, 0}, {unload_bits, 0}, {unload_bits, 0}, {unload_scripts, 0}, {unload_scripts, 775}, {unload_match, 0}, 4u, 2, true, 67228u, 30, 0, 198, 3},
    {"formation", {unload_craft, 0}, {unload_order, 0}, 0u, 16777216u, 0, 0, {1000, 20, 2000}, {unload_seat, 0}, {unload_definition, 0}, {unload_weapon, 0}, {unload_weapon, 0}, {unload_weapon, 0}, {-1, 0}, {-1, 0}, 16777216u, 16777216u, {unload_enemy, 0}, 16777216u, 2u, 0u, 0, 0, {-1, 0}, {10, 11, 12}, 4u, {unload_cargo, 0}, 0u, 0u, {unload_other, 0}, {unload_other, 0}, {unload_bits, 0}, {unload_bits, 0}, {unload_bits, 0}, {unload_bits, 0}, {unload_scripts, 0}, {unload_scripts, 775}, {unload_match, 0}, 1u, 0, false, 0, 30, 2, 201, 10},
    {"clear squad", {unload_craft, 0}, {unload_order, 0}, 0u, 16777216u, 0, 0, {1000, 20, 2000}, {unload_seat, 0}, {unload_definition, 0}, {unload_weapon, 0}, {unload_weapon, 0}, {unload_weapon, 0}, {-1, 0}, {-1, 0}, 16777216u, 16777216u, {unload_enemy, 0}, 16777216u, 1u, 134217728u, 0, 0, {-1, 0}, {10, 11, 12}, 4u, {unload_cargo, 0}, 0u, 0u, {unload_other, 0}, {unload_other, 0}, {unload_bits, 0}, {unload_bits, 0}, {unload_bits, 0}, {unload_bits, 0}, {unload_scripts, 0}, {unload_scripts, 775}, {unload_match, 0}, 10u, 1, true, 168070u, 32, 1, 211, 2},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct UnloadChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr UnloadChange unload_changes[] = {
    {unload_storage, 4, 0x0d},
    {unload_order, 7, 0x07},
    {unload_order, 7, 0x07},
    {unload_order, 6, 0x1c},
    {unload_order, 7, 0x07},
    {unload_order, 6, 0x1c},
    {unload_order, 7, 0x07},
    {unload_order, 6, 0x1c},
    {unload_order, 7, 0x07},
    {unload_order, 6, 0x00},
    {unload_storage, 4, 0x13},
    {unload_order, 6, 0x1c},
    {unload_order, 7, 0x07},
    {unload_order, 6, 0x00},
    {unload_storage, 4, 0x0f},
    {unload_order, 6, 0x1c},
    {unload_order, 7, 0x07},
    {unload_order, 79, 0xc0},
    {unload_order, 80, 0xff},
    {unload_order, 81, 0xff},
    {unload_order, 6, 0x1c},
    {unload_order, 7, 0x07},
    {unload_order, 34, 0x0a},
    {unload_order, 38, 0x0b},
    {unload_order, 42, 0x0c},
    {unload_order, 78, 0x2f},
    {unload_order, 79, 0xee},
    {unload_order, 82, 0x01},
    {unload_order, 6, 0x00},
    {unload_storage, 4, 0x15},
    {unload_order, 93, 0x08},
    {unload_storage, 4, 0x0c},
    {unload_order, 93, 0x00},
};
enum UnloadCalled : uint8_t { unload_calls_alloc, unload_calls_free, unload_calls_compare, unload_calls_ctor, unload_calls_dtor, unload_calls_qhead, unload_calls_qfront, unload_calls_wait, unload_calls_clear, unload_calls_attach, unload_calls_qchosen, unload_calls_pick, unload_calls_choose, unload_calls_goal, unload_calls_mark, unload_calls_leave, unload_calls_span, unload_calls_flight, unload_calls_notify, unload_calls_selected, unload_calls_target, unload_calls_damage, unload_calls_store, unload_calls_lift, unload_calls_build, unload_calls_visit, unload_calls_vecfree };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct UnloadCall {
    UnloadCalled called{};
    uint8_t argument_count{};
    UnloadRef arguments[13]{};
    UnloadRef result{};
};
inline constexpr UnloadCall unload_calls[] = {
    {unload_calls_alloc, 1, {{-1, 114}}, {unload_storage, 0}},
    {unload_calls_compare, 2, {{-1, 16}, {-3, 0}}, {-1, 0}},
    {unload_calls_compare, 2, {{-1, 8}, {-3, 0}}, {-1, 4294967295}},
    {unload_calls_compare, 2, {{-1, 12}, {-3, 0}}, {-1, 4294967295}},
    {unload_calls_compare, 2, {{-1, 14}, {-3, 0}}, {-1, 0}},
    {unload_calls_compare, 2, {{-1, 13}, {-3, 0}}, {-1, 4294967295}},
    {unload_calls_compare, 2, {{-1, 14}, {-3, 0}}, {-1, 0}},
    {unload_calls_ctor, 13, {{unload_storage, 0}, {-2, 0}, {unload_cargo, 0}, {unload_order, 34}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {unload_storage, 0}},
    {unload_calls_qfront, 2, {{unload_craft, 0}, {unload_storage, 0}}, {-1, 0}},
    {unload_calls_alloc, 1, {{-1, 54}}, {unload_storage, 0}},
    {unload_calls_goal, 3, {{unload_storage, 0}, {unload_order, 0}, {-2, 0}}, {unload_storage, 0}},
    {unload_calls_mark, 2, {{unload_storage, 0}, {-1, 128}}, {-1, 0}},
    {unload_calls_attach, 2, {{unload_order, 0}, {unload_storage, 0}}, {-1, 0}},
    {unload_calls_alloc, 1, {{-1, 54}}, {unload_storage, 0}},
    {unload_calls_goal, 3, {{unload_storage, 0}, {unload_order, 0}, {-2, 0}}, {unload_storage, 0}},
    {unload_calls_mark, 2, {{unload_storage, 0}, {-1, 128}}, {-1, 0}},
    {unload_calls_attach, 2, {{unload_order, 0}, {unload_storage, 0}}, {-1, 0}},
    {unload_calls_span, 3, {{unload_craft, 0}, {-1, 1}, {-1, 4}}, {-1, 0}},
    {unload_calls_qchosen, 6, {{unload_craft, 0}, {unload_credit, 0}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {unload_calls_target, 2, {{unload_craft, 0}, {-1, 0}}, {unload_dead, 0}},
    {unload_calls_store, 3, {{unload_craft, 0}, {unload_credit, 0}, {-1, 0}}, {-1, 0}},
    {unload_calls_target, 2, {{unload_craft, 0}, {-1, 1}}, {unload_other, 0}},
    {unload_calls_damage, 3, {{unload_craft, 0}, {unload_other, 0}, {-1, 1}}, {-1, 0}},
    {unload_calls_store, 3, {{unload_craft, 0}, {unload_credit, 0}, {-1, 1}}, {-1, 0}},
    {unload_calls_target, 2, {{unload_craft, 0}, {-1, 2}}, {unload_credit, 0}},
    {unload_calls_damage, 3, {{unload_craft, 0}, {unload_credit, 0}, {-1, 2}}, {-1, 1}},
    {unload_calls_lift, 2, {{unload_craft, 0}, {unload_cargo, 0}}, {-1, 0}},
    {unload_calls_build, 2, {{unload_craft, 0}, {unload_cargo, 0}}, {-1, 0}},
    {unload_calls_alloc, 1, {{-1, 54}}, {unload_storage, 0}},
    {unload_calls_goal, 3, {{unload_storage, 0}, {unload_order, 0}, {-2, 0}}, {unload_storage, 0}},
    {unload_calls_mark, 2, {{unload_storage, 0}, {-1, 128}}, {-1, 0}},
    {unload_calls_attach, 2, {{unload_order, 0}, {unload_storage, 0}}, {-1, 0}},
    {unload_calls_wait, 2, {{unload_order, 0}, {-1, 15}}, {-1, 0}},
    {unload_calls_span, 3, {{unload_craft, 0}, {-1, 1}, {-1, 4}}, {-1, 0}},
    {unload_calls_qchosen, 6, {{unload_craft, 0}, {unload_credit, 0}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {unload_calls_lift, 2, {{unload_craft, 0}, {unload_cargo, 0}}, {-1, 0}},
    {unload_calls_build, 2, {{unload_craft, 0}, {unload_cargo, 0}}, {-1, 0}},
    {unload_calls_alloc, 1, {{-1, 54}}, {unload_storage, 0}},
    {unload_calls_goal, 3, {{unload_storage, 0}, {unload_order, 0}, {-2, 0}}, {unload_storage, 0}},
    {unload_calls_mark, 2, {{unload_storage, 0}, {-1, 128}}, {-1, 0}},
    {unload_calls_attach, 2, {{unload_order, 0}, {unload_storage, 0}}, {-1, 0}},
    {unload_calls_wait, 2, {{unload_order, 0}, {-1, 15}}, {-1, 0}},
    {unload_calls_span, 3, {{unload_craft, 0}, {-1, 1}, {-1, 4}}, {-1, 0}},
    {unload_calls_lift, 2, {{unload_craft, 0}, {unload_cargo, 0}}, {-1, 0}},
    {unload_calls_build, 2, {{unload_craft, 0}, {unload_cargo, 0}}, {-1, 0}},
    {unload_calls_alloc, 1, {{-1, 54}}, {unload_storage, 0}},
    {unload_calls_goal, 3, {{unload_storage, 0}, {unload_order, 0}, {-2, 0}}, {unload_storage, 0}},
    {unload_calls_mark, 2, {{unload_storage, 0}, {-1, 128}}, {-1, 0}},
    {unload_calls_attach, 2, {{unload_order, 0}, {unload_storage, 0}}, {-1, 0}},
    {unload_calls_wait, 2, {{unload_order, 0}, {-1, 15}}, {-1, 0}},
    {unload_calls_span, 3, {{unload_craft, 0}, {-1, 1}, {-1, 4}}, {-1, 0}},
    {unload_calls_lift, 2, {{unload_craft, 0}, {unload_cargo, 0}}, {-1, 0}},
    {unload_calls_build, 2, {{unload_craft, 0}, {unload_cargo, 0}}, {-1, 0}},
    {unload_calls_compare, 2, {{-1, 16}, {-3, 0}}, {-1, 0}},
    {unload_calls_compare, 2, {{-1, 8}, {-3, 0}}, {-1, 4294967295}},
    {unload_calls_compare, 2, {{-1, 12}, {-3, 0}}, {-1, 4294967295}},
    {unload_calls_compare, 2, {{-1, 14}, {-3, 0}}, {-1, 4294967295}},
    {unload_calls_compare, 2, {{-1, 15}, {-3, 0}}, {-1, 0}},
    {unload_calls_compare, 2, {{-1, 15}, {-3, 0}}, {-1, 0}},
    {unload_calls_compare, 2, {{-1, 16}, {-3, 0}}, {-1, 4294967295}},
    {unload_calls_compare, 2, {{-1, 24}, {-3, 0}}, {-1, 0}},
    {unload_calls_compare, 2, {{-1, 20}, {-3, 0}}, {-1, 0}},
    {unload_calls_compare, 2, {{-1, 18}, {-3, 0}}, {-1, 0}},
    {unload_calls_compare, 2, {{-1, 17}, {-3, 0}}, {-1, 0}},
    {unload_calls_compare, 2, {{-1, 17}, {-3, 0}}, {-1, 0}},
    {unload_calls_compare, 2, {{-1, 16}, {-3, 0}}, {-1, 4294967295}},
    {unload_calls_compare, 2, {{-1, 24}, {-3, 0}}, {-1, 0}},
    {unload_calls_compare, 2, {{-1, 20}, {-3, 0}}, {-1, 0}},
    {unload_calls_compare, 2, {{-1, 18}, {-3, 0}}, {-1, 4294967295}},
    {unload_calls_compare, 2, {{-1, 19}, {-3, 0}}, {-1, 0}},
    {unload_calls_compare, 2, {{-1, 19}, {-3, 0}}, {-1, 0}},
    {unload_calls_build, 2, {{unload_craft, 0}, {unload_other, 0}}, {-1, 1}},
    {unload_calls_attach, 2, {{unload_order, 0}, {-1, 0}}, {-1, 0}},
    {unload_calls_compare, 2, {{-1, 16}, {-3, 0}}, {-1, 4294967295}},
    {unload_calls_compare, 2, {{-1, 24}, {-3, 0}}, {-1, 0}},
    {unload_calls_compare, 2, {{-1, 20}, {-3, 0}}, {-1, 0}},
    {unload_calls_compare, 2, {{-1, 18}, {-3, 0}}, {-1, 4294967295}},
    {unload_calls_compare, 2, {{-1, 19}, {-3, 0}}, {-1, 4294967295}},
    {unload_calls_compare, 2, {{-1, 20}, {-3, 0}}, {-1, 0}},
    {unload_calls_alloc, 1, {{-1, 114}}, {unload_storage, 0}},
    {unload_calls_ctor, 13, {{unload_storage, 0}, {-1, 19}, {unload_other, 0}, {unload_follow, 34}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {unload_storage, 0}},
    {unload_calls_qhead, 2, {{unload_craft, 0}, {unload_storage, 0}}, {-1, 0}},
    {unload_calls_span, 3, {{unload_craft, 0}, {-1, 1}, {-1, 4}}, {-1, 0}},
    {unload_calls_lift, 2, {{unload_craft, 0}, {unload_cargo, 0}}, {-1, 0}},
    {unload_calls_build, 2, {{unload_craft, 0}, {unload_cargo, 0}}, {-1, 0}},
    {unload_calls_compare, 2, {{-1, 16}, {-3, 0}}, {-1, 0}},
    {unload_calls_compare, 2, {{-1, 8}, {-3, 0}}, {-1, 4294967295}},
    {unload_calls_compare, 2, {{-1, 12}, {-3, 0}}, {-1, 4294967295}},
    {unload_calls_compare, 2, {{-1, 14}, {-3, 0}}, {-1, 4294967295}},
    {unload_calls_compare, 2, {{-1, 15}, {-3, 0}}, {-1, 0}},
    {unload_calls_compare, 2, {{-1, 15}, {-3, 0}}, {-1, 0}},
    {unload_calls_compare, 2, {{-1, 16}, {-3, 0}}, {-1, 4294967295}},
    {unload_calls_compare, 2, {{-1, 24}, {-3, 0}}, {-1, 0}},
    {unload_calls_compare, 2, {{-1, 20}, {-3, 0}}, {-1, 0}},
    {unload_calls_compare, 2, {{-1, 18}, {-3, 0}}, {-1, 0}},
    {unload_calls_compare, 2, {{-1, 17}, {-3, 0}}, {-1, 0}},
    {unload_calls_compare, 2, {{-1, 17}, {-3, 0}}, {-1, 0}},
    {unload_calls_compare, 2, {{-1, 16}, {-3, 0}}, {-1, 4294967295}},
    {unload_calls_compare, 2, {{-1, 24}, {-3, 0}}, {-1, 0}},
    {unload_calls_compare, 2, {{-1, 20}, {-3, 0}}, {-1, 0}},
    {unload_calls_compare, 2, {{-1, 18}, {-3, 0}}, {-1, 4294967295}},
    {unload_calls_compare, 2, {{-1, 19}, {-3, 0}}, {-1, 0}},
    {unload_calls_compare, 2, {{-1, 19}, {-3, 0}}, {-1, 0}},
    {unload_calls_build, 2, {{unload_craft, 0}, {unload_other, 0}}, {-1, 1}},
    {unload_calls_attach, 2, {{unload_order, 0}, {-1, 0}}, {-1, 0}},
    {unload_calls_compare, 2, {{-1, 16}, {-3, 0}}, {-1, 0}},
    {unload_calls_compare, 2, {{-1, 8}, {-3, 0}}, {-1, 0}},
    {unload_calls_compare, 2, {{-1, 4}, {-3, 0}}, {-1, 0}},
    {unload_calls_compare, 2, {{-1, 2}, {-3, 0}}, {-1, 0}},
    {unload_calls_compare, 2, {{-1, 1}, {-3, 0}}, {-1, 0}},
    {unload_calls_compare, 2, {{-1, 1}, {-3, 0}}, {-1, 1}},
    {unload_calls_alloc, 1, {{-1, 54}}, {unload_storage, 0}},
    {unload_calls_goal, 3, {{unload_storage, 0}, {unload_order, 0}, {-2, 0}}, {unload_storage, 0}},
    {unload_calls_mark, 2, {{unload_storage, 0}, {-1, 128}}, {-1, 0}},
    {unload_calls_attach, 2, {{unload_order, 0}, {unload_storage, 0}}, {-1, 0}},
    {unload_calls_wait, 2, {{unload_order, 0}, {-1, 15}}, {-1, 0}},
    {unload_calls_span, 3, {{unload_craft, 0}, {-1, 1}, {-1, 4}}, {-1, 0}},
    {unload_calls_lift, 2, {{unload_craft, 0}, {unload_cargo, 0}}, {-1, 0}},
    {unload_calls_build, 2, {{unload_craft, 0}, {unload_cargo, 0}}, {-1, 0}},
    {unload_calls_compare, 2, {{-1, 16}, {-3, 0}}, {-1, 0}},
    {unload_calls_compare, 2, {{-1, 8}, {-3, 0}}, {-1, 4294967295}},
    {unload_calls_compare, 2, {{-1, 12}, {-3, 0}}, {-1, 4294967295}},
    {unload_calls_compare, 2, {{-1, 14}, {-3, 0}}, {-1, 4294967295}},
    {unload_calls_compare, 2, {{-1, 15}, {-3, 0}}, {-1, 0}},
    {unload_calls_compare, 2, {{-1, 15}, {-3, 0}}, {-1, 0}},
    {unload_calls_compare, 2, {{-1, 16}, {-3, 0}}, {-1, 0}},
    {unload_calls_compare, 2, {{-1, 8}, {-3, 0}}, {-1, 4294967295}},
    {unload_calls_compare, 2, {{-1, 12}, {-3, 0}}, {-1, 4294967295}},
    {unload_calls_compare, 2, {{-1, 14}, {-3, 0}}, {-1, 4294967295}},
    {unload_calls_compare, 2, {{-1, 15}, {-3, 0}}, {-1, 4294967295}},
    {unload_calls_compare, 2, {{-1, 16}, {-3, 0}}, {-1, 0}},
    {unload_calls_compare, 2, {{-1, 16}, {-3, 0}}, {-1, 4294967295}},
    {unload_calls_compare, 2, {{-1, 24}, {-3, 0}}, {-1, 0}},
    {unload_calls_compare, 2, {{-1, 20}, {-3, 0}}, {-1, 0}},
    {unload_calls_compare, 2, {{-1, 18}, {-3, 0}}, {-1, 0}},
    {unload_calls_compare, 2, {{-1, 17}, {-3, 0}}, {-1, 0}},
    {unload_calls_compare, 2, {{-1, 17}, {-3, 0}}, {-1, 0}},
    {unload_calls_compare, 2, {{-1, 16}, {-3, 0}}, {-1, 4294967295}},
    {unload_calls_compare, 2, {{-1, 24}, {-3, 0}}, {-1, 0}},
    {unload_calls_compare, 2, {{-1, 20}, {-3, 0}}, {-1, 0}},
    {unload_calls_compare, 2, {{-1, 18}, {-3, 0}}, {-1, 4294967295}},
    {unload_calls_compare, 2, {{-1, 19}, {-3, 0}}, {-1, 0}},
    {unload_calls_compare, 2, {{-1, 19}, {-3, 0}}, {-1, 0}},
    {unload_calls_compare, 2, {{-1, 16}, {-3, 0}}, {-1, 4294967295}},
    {unload_calls_compare, 2, {{-1, 24}, {-3, 0}}, {-1, 0}},
    {unload_calls_compare, 2, {{-1, 20}, {-3, 0}}, {-1, 0}},
    {unload_calls_compare, 2, {{-1, 18}, {-3, 0}}, {-1, 0}},
    {unload_calls_compare, 2, {{-1, 17}, {-3, 0}}, {-1, 4294967295}},
    {unload_calls_compare, 2, {{-1, 18}, {-3, 0}}, {-1, 0}},
    {unload_calls_compare, 2, {{-1, 16}, {-3, 0}}, {-1, 4294967295}},
    {unload_calls_compare, 2, {{-1, 24}, {-3, 0}}, {-1, 0}},
    {unload_calls_compare, 2, {{-1, 20}, {-3, 0}}, {-1, 4294967295}},
    {unload_calls_compare, 2, {{-1, 22}, {-3, 0}}, {-1, 0}},
    {unload_calls_compare, 2, {{-1, 21}, {-3, 0}}, {-1, 0}},
    {unload_calls_compare, 2, {{-1, 21}, {-3, 0}}, {-1, 0}},
    {unload_calls_compare, 2, {{-1, 16}, {-3, 0}}, {-1, 4294967295}},
    {unload_calls_compare, 2, {{-1, 24}, {-3, 0}}, {-1, 0}},
    {unload_calls_compare, 2, {{-1, 20}, {-3, 0}}, {-1, 0}},
    {unload_calls_compare, 2, {{-1, 18}, {-3, 0}}, {-1, 4294967295}},
    {unload_calls_compare, 2, {{-1, 19}, {-3, 0}}, {-1, 4294967295}},
    {unload_calls_compare, 2, {{-1, 20}, {-3, 0}}, {-1, 0}},
    {unload_calls_compare, 2, {{-1, 16}, {-3, 0}}, {-1, 0}},
    {unload_calls_compare, 2, {{-1, 8}, {-3, 0}}, {-1, 4294967295}},
    {unload_calls_compare, 2, {{-1, 12}, {-3, 0}}, {-1, 4294967295}},
    {unload_calls_compare, 2, {{-1, 14}, {-3, 0}}, {-1, 4294967295}},
    {unload_calls_compare, 2, {{-1, 15}, {-3, 0}}, {-1, 4294967295}},
    {unload_calls_compare, 2, {{-1, 16}, {-3, 0}}, {-1, 0}},
    {unload_calls_lift, 2, {{unload_craft, 0}, {unload_other, 0}}, {-1, 1}},
    {unload_calls_attach, 2, {{unload_order, 0}, {-1, 0}}, {-1, 0}},
    {unload_calls_alloc, 1, {{-1, 114}}, {unload_storage, 0}},
    {unload_calls_ctor, 13, {{unload_storage, 0}, {-1, 15}, {unload_other, 0}, {unload_follow, 34}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {unload_storage, 0}},
    {unload_calls_qhead, 2, {{unload_craft, 0}, {unload_storage, 0}}, {-1, 0}},
    {unload_calls_span, 3, {{unload_craft, 0}, {-1, 1}, {-1, 4}}, {-1, 0}},
    {unload_calls_lift, 2, {{unload_craft, 0}, {unload_cargo, 0}}, {-1, 0}},
    {unload_calls_build, 2, {{unload_craft, 0}, {unload_cargo, 0}}, {-1, 0}},
    {unload_calls_alloc, 1, {{-1, 54}}, {unload_storage, 0}},
    {unload_calls_goal, 3, {{unload_storage, 0}, {unload_order, 0}, {-2, 0}}, {unload_storage, 0}},
    {unload_calls_mark, 2, {{unload_storage, 0}, {-1, 128}}, {-1, 0}},
    {unload_calls_attach, 2, {{unload_order, 0}, {unload_storage, 0}}, {-1, 0}},
    {unload_calls_wait, 2, {{unload_order, 0}, {-1, 15}}, {-1, 0}},
    {unload_calls_span, 3, {{unload_craft, 0}, {-1, 1}, {-1, 4}}, {-1, 0}},
    {unload_calls_lift, 2, {{unload_craft, 0}, {unload_cargo, 0}}, {-1, 0}},
    {unload_calls_build, 2, {{unload_craft, 0}, {unload_cargo, 0}}, {-1, 0}},
    {unload_calls_selected, 1, {{unload_craft, 0}}, {-1, 0}},
    {unload_calls_alloc, 1, {{-1, 54}}, {unload_storage, 0}},
    {unload_calls_goal, 3, {{unload_storage, 0}, {unload_order, 0}, {-2, 0}}, {unload_storage, 0}},
    {unload_calls_mark, 2, {{unload_storage, 0}, {-1, 128}}, {-1, 0}},
    {unload_calls_attach, 2, {{unload_order, 0}, {unload_storage, 0}}, {-1, 0}},
    {unload_calls_wait, 2, {{unload_order, 0}, {-1, 15}}, {-1, 0}},
    {unload_calls_span, 3, {{unload_craft, 0}, {-1, 1}, {-1, 4}}, {-1, 0}},
    {unload_calls_flight, 4, {{unload_craft, 0}, {unload_order, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {unload_calls_span, 3, {{unload_craft, 0}, {-1, 1}, {-1, 4}}, {-1, 0}},
    {unload_calls_lift, 2, {{unload_craft, 0}, {unload_cargo, 0}}, {-1, 1}},
    {unload_calls_choose, 6, {{-2, 0}, {-1, 8}, {unload_craft, 0}, {unload_cargo, 0}, {-1, 0}, {-1, 0}}, {-1, 3141606}},
    {unload_calls_attach, 2, {{unload_order, 0}, {-1, 0}}, {-1, 0}},
    {unload_calls_alloc, 1, {{-1, 114}}, {unload_storage, 0}},
    {unload_calls_ctor, 13, {{unload_storage, 0}, {-1, 21}, {unload_cargo, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {unload_storage, 0}},
    {unload_calls_qhead, 2, {{unload_craft, 0}, {unload_storage, 0}}, {-1, 0}},
    {unload_calls_span, 3, {{unload_craft, 0}, {-1, 1}, {-1, 4}}, {-1, 1}},
    {unload_calls_leave, 1, {{unload_craft, 0}}, {-1, 0}},
    {unload_calls_clear, 2, {{unload_craft, 0}, {-1, 0}}, {-1, 0}},
    {unload_calls_span, 3, {{unload_craft, 0}, {-1, 1}, {-1, 4}}, {-1, 1}},
    {unload_calls_alloc, 1, {{-1, 114}}, {unload_storage, 0}},
    {unload_calls_compare, 2, {{-1, 16}, {-3, 0}}, {-1, 0}},
    {unload_calls_compare, 2, {{-1, 8}, {-3, 0}}, {-1, 4294967295}},
    {unload_calls_compare, 2, {{-1, 12}, {-3, 0}}, {-1, 4294967295}},
    {unload_calls_compare, 2, {{-1, 14}, {-3, 0}}, {-1, 0}},
    {unload_calls_compare, 2, {{-1, 13}, {-3, 0}}, {-1, 0}},
    {unload_calls_compare, 2, {{-1, 13}, {-3, 0}}, {-1, 0}},
    {unload_calls_ctor, 13, {{unload_storage, 0}, {-1, 12}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 4294967293}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {unload_storage, 0}},
    {unload_calls_qhead, 2, {{unload_craft, 0}, {unload_storage, 0}}, {-1, 0}},
    {unload_calls_span, 3, {{unload_craft, 0}, {-1, 1}, {-1, 4}}, {-1, 0}},
    {unload_calls_notify, 2, {{unload_craft, 0}, {-1, 3}}, {-1, 0}},
};
// End of reference cases kjtxxgrgkv.

// Reference cases, generated: set mpqmkkswxj, 11 cases. Do not edit by hand.
enum EvadeBuffer : int8_t { evade_craft, evade_cargo, evade_credit, evade_other, evade_dead, evade_order, evade_next, evade_follow, evade_storage, evade_visits, evade_scripts, evade_seat, evade_enemy, evade_weapon, evade_bits, evade_definition, evade_match };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct EvadeRef {
    int8_t buffer{};
    int64_t offset{};
};
struct EvadeCase {
    const char* name{};
    EvadeRef unit{};
    EvadeRef piece{};
    uint32_t reason{};
    uint32_t craft_flags{};
    int8_t craft_stage{};
    int32_t craft_altitude{};
    int32_t craft_position[3]{};
    EvadeRef craft_owner{};
    EvadeRef craft_definition{};
    EvadeRef craft_weapon0{};
    EvadeRef craft_weapon1{};
    EvadeRef craft_weapon2{};
    EvadeRef cargo_credit{};
    EvadeRef cargo_node{};
    uint32_t cargo_flags{};
    uint32_t credit_flags{};
    EvadeRef credit_owner{};
    uint32_t other_flags{};
    uint8_t order_state{};
    uint32_t order_marks{};
    int32_t order_extra{};
    int32_t order_limit{};
    EvadeRef order_next{};
    int32_t order_goal[3]{};
    uint32_t order_pieces{};
    EvadeRef order_target{};
    uint32_t next_marks{};
    uint8_t follow_kind{};
    EvadeRef follow_target{};
    EvadeRef visits_first{};
    EvadeRef definition_a{};
    EvadeRef definition_b{};
    EvadeRef definition_c{};
    EvadeRef definition_excluded{};
    EvadeRef first{};
    EvadeRef end{};
    EvadeRef game{};
    uint32_t seed{};
    int32_t result{};
    bool seed_written{};
    uint32_t seed_after{};
    /// Index into evade_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into evade_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr EvadeCase evade_cases[] = {
    {"cancel unarmed", {evade_craft, 0}, {evade_order, 0}, 512u, 16777216u, 0, 0, {1000, 20, 2000}, {evade_seat, 0}, {evade_definition, 0}, {evade_weapon, 0}, {evade_weapon, 0}, {evade_weapon, 0}, {-1, 0}, {-1, 0}, 16777216u, 16777216u, {evade_enemy, 0}, 16777216u, 2u, 0u, 0, 0, {-1, 0}, {10, 11, 12}, 4u, {-1, 0}, 0u, 0u, {evade_other, 0}, {evade_other, 0}, {evade_bits, 0}, {evade_bits, 0}, {evade_bits, 0}, {evade_bits, 0}, {evade_scripts, 0}, {evade_scripts, 775}, {evade_match, 0}, 1u, 7, false, 0, 0, 0, 0, 0},
    {"cancel armed", {evade_craft, 0}, {evade_order, 0}, 512u, 150994944u, 0, 0, {1000, 20, 2000}, {evade_seat, 0}, {evade_definition, 0}, {evade_weapon, 0}, {evade_weapon, 0}, {evade_weapon, 0}, {-1, 0}, {-1, 0}, 16777216u, 16777216u, {evade_enemy, 0}, 16777216u, 2u, 0u, 0, 0, {-1, 0}, {10, 11, 12}, 4u, {-1, 0}, 0u, 0u, {evade_other, 0}, {evade_other, 0}, {evade_bits, 0}, {evade_bits, 0}, {evade_bits, 0}, {evade_bits, 0}, {evade_scripts, 0}, {evade_scripts, 775}, {evade_match, 0}, 1u, 5, false, 0, 0, 0, 0, 0},
    {"keep squad", {evade_craft, 0}, {evade_order, 0}, 0u, 150994944u, 0, 0, {1000, 20, 2000}, {evade_seat, 0}, {evade_definition, 0}, {evade_weapon, 0}, {evade_weapon, 0}, {evade_weapon, 0}, {-1, 0}, {-1, 0}, 16777216u, 16777216u, {evade_enemy, 0}, 16777216u, 2u, 134217728u, 0, 0, {evade_next, 0}, {10, 11, 12}, 4u, {-1, 0}, 16777216u, 0u, {evade_other, 0}, {evade_other, 0}, {evade_bits, 0}, {evade_bits, 0}, {evade_bits, 0}, {evade_bits, 0}, {evade_scripts, 0}, {evade_scripts, 775}, {evade_match, 0}, 2u, 8, true, 33614u, 0, 0, 0, 1},
    {"leave squad", {evade_craft, 0}, {evade_order, 0}, 0u, 150994944u, 0, 0, {1000, 20, 2000}, {evade_seat, 0}, {evade_definition, 0}, {evade_weapon, 0}, {evade_weapon, 0}, {evade_weapon, 0}, {-1, 0}, {-1, 0}, 16777216u, 16777216u, {evade_enemy, 0}, 16777216u, 2u, 134217728u, 0, 0, {evade_next, 0}, {10, 11, 12}, 4u, {-1, 0}, 83886080u, 0u, {evade_other, 0}, {evade_other, 0}, {evade_bits, 0}, {evade_bits, 0}, {evade_bits, 0}, {evade_bits, 0}, {evade_scripts, 0}, {evade_scripts, 775}, {evade_match, 0}, 2u, 8, true, 33614u, 0, 0, 1, 2},
    {"lateral 99 0", {evade_craft, 0}, {evade_order, 0}, 0u, 150994944u, 0, 0, {1000, 20, 2000}, {evade_seat, 0}, {evade_definition, 0}, {evade_weapon, 0}, {evade_weapon, 0}, {evade_weapon, 0}, {-1, 0}, {-1, 0}, 16777216u, 16777216u, {evade_enemy, 0}, 16777216u, 2u, 0u, 99, 0, {-1, 0}, {10, 11, 12}, 4u, {-1, 0}, 0u, 0u, {evade_other, 0}, {evade_other, 0}, {evade_bits, 0}, {evade_bits, 0}, {evade_bits, 0}, {evade_bits, 0}, {evade_scripts, 0}, {evade_scripts, 775}, {evade_match, 0}, 1u, 0, false, 0, 0, 2, 3, 10},
    {"lateral 99 1", {evade_craft, 0}, {evade_order, 0}, 0u, 150994944u, 0, 0, {1000, 20, 2000}, {evade_seat, 0}, {evade_definition, 0}, {evade_weapon, 0}, {evade_weapon, 0}, {evade_weapon, 0}, {-1, 0}, {-1, 0}, 16777216u, 16777216u, {evade_enemy, 0}, 16777216u, 2u, 0u, 99, 1, {-1, 0}, {10, 11, 12}, 4u, {-1, 0}, 0u, 0u, {evade_other, 0}, {evade_other, 0}, {evade_bits, 0}, {evade_bits, 0}, {evade_bits, 0}, {evade_bits, 0}, {evade_scripts, 0}, {evade_scripts, 775}, {evade_match, 0}, 1u, 0, false, 0, 2, 2, 13, 10},
    {"lateral 100 0", {evade_craft, 0}, {evade_order, 0}, 0u, 150994944u, 0, 0, {1000, 20, 2000}, {evade_seat, 0}, {evade_definition, 0}, {evade_weapon, 0}, {evade_weapon, 0}, {evade_weapon, 0}, {-1, 0}, {-1, 0}, 16777216u, 16777216u, {evade_enemy, 0}, 16777216u, 2u, 0u, 100, 0, {-1, 0}, {10, 11, 12}, 4u, {-1, 0}, 0u, 0u, {evade_other, 0}, {evade_other, 0}, {evade_bits, 0}, {evade_bits, 0}, {evade_bits, 0}, {evade_bits, 0}, {evade_scripts, 0}, {evade_scripts, 775}, {evade_match, 0}, 1u, 0, false, 0, 4, 2, 23, 10},
    {"lateral 100 1", {evade_craft, 0}, {evade_order, 0}, 0u, 150994944u, 0, 0, {1000, 20, 2000}, {evade_seat, 0}, {evade_definition, 0}, {evade_weapon, 0}, {evade_weapon, 0}, {evade_weapon, 0}, {-1, 0}, {-1, 0}, 16777216u, 16777216u, {evade_enemy, 0}, 16777216u, 2u, 0u, 100, 1, {-1, 0}, {10, 11, 12}, 4u, {-1, 0}, 0u, 0u, {evade_other, 0}, {evade_other, 0}, {evade_bits, 0}, {evade_bits, 0}, {evade_bits, 0}, {evade_bits, 0}, {evade_scripts, 0}, {evade_scripts, 775}, {evade_match, 0}, 1u, 0, false, 0, 6, 2, 33, 10},
    {"evading", {evade_craft, 0}, {evade_order, 0}, 1024u, 150994944u, 0, 0, {1000, 20, 2000}, {evade_seat, 0}, {evade_definition, 0}, {evade_weapon, 0}, {evade_weapon, 0}, {evade_weapon, 0}, {-1, 0}, {-1, 0}, 16777216u, 16777216u, {evade_enemy, 0}, 16777216u, 1u, 0u, 0, 0, {-1, 0}, {10, 11, 12}, 4u, {-1, 0}, 0u, 0u, {evade_other, 0}, {evade_other, 0}, {evade_bits, 0}, {evade_bits, 0}, {evade_bits, 0}, {evade_bits, 0}, {evade_scripts, 0}, {evade_scripts, 775}, {evade_match, 0}, 1u, 2, true, 282475249u, 8, 5, 43, 9},
    {"clear squad", {evade_craft, 0}, {evade_order, 0}, 0u, 150994944u, 0, 0, {1000, 20, 2000}, {evade_seat, 0}, {evade_definition, 0}, {evade_weapon, 0}, {evade_weapon, 0}, {evade_weapon, 0}, {-1, 0}, {-1, 0}, 16777216u, 16777216u, {evade_enemy, 0}, 16777216u, 0u, 134217728u, 0, 0, {-1, 0}, {10, 11, 12}, 4u, {-1, 0}, 0u, 0u, {evade_other, 0}, {evade_other, 0}, {evade_bits, 0}, {evade_bits, 0}, {evade_bits, 0}, {evade_bits, 0}, {evade_scripts, 0}, {evade_scripts, 775}, {evade_match, 0}, 25u, 1, true, 619430284u, 13, 3, 52, 2},
    {"flight", {evade_craft, 0}, {evade_order, 0}, 0u, 150994944u, 0, 0, {1000, 20, 2000}, {evade_seat, 0}, {evade_definition, 0}, {evade_weapon, 0}, {evade_weapon, 0}, {evade_weapon, 0}, {-1, 0}, {-1, 0}, 16777216u, 16777216u, {evade_enemy, 0}, 16777216u, 0u, 0u, 0, 0, {-1, 0}, {0, 0, 0}, 4u, {-1, 0}, 0u, 0u, {evade_other, 0}, {evade_other, 0}, {evade_bits, 0}, {evade_bits, 0}, {evade_bits, 0}, {evade_bits, 0}, {evade_scripts, 0}, {evade_scripts, 775}, {evade_match, 0}, 12345u, 1, true, 207482415u, 16, 8, 54, 2},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct EvadeChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr EvadeChange evade_changes[] = {
    {evade_order, 93, 0x08},
    {evade_storage, 4, 0x0c},
    {evade_order, 93, 0x08},
    {evade_storage, 4, 0x0c},
    {evade_order, 93, 0x08},
    {evade_storage, 4, 0x0c},
    {evade_order, 93, 0x08},
    {evade_storage, 4, 0x0c},
    {evade_order, 7, 0x07},
    {evade_order, 78, 0x04},
    {evade_order, 79, 0xa9},
    {evade_order, 80, 0xff},
    {evade_order, 81, 0xff},
    {evade_order, 78, 0x8c},
    {evade_order, 79, 0xc1},
    {evade_order, 93, 0x00},
    {evade_order, 34, 0xe8},
    {evade_order, 35, 0x03},
    {evade_order, 38, 0x14},
    {evade_order, 42, 0xd0},
    {evade_order, 43, 0x07},
    {evade_order, 78, 0x2f},
    {evade_order, 79, 0xee},
    {evade_order, 82, 0x01},
};
enum EvadeCalled : uint8_t { evade_calls_alloc, evade_calls_free, evade_calls_compare, evade_calls_ctor, evade_calls_dtor, evade_calls_qhead, evade_calls_qfront, evade_calls_wait, evade_calls_clear, evade_calls_attach, evade_calls_qchosen, evade_calls_pick, evade_calls_choose, evade_calls_goal, evade_calls_mark, evade_calls_leave, evade_calls_span, evade_calls_flight, evade_calls_notify, evade_calls_selected, evade_calls_target, evade_calls_damage, evade_calls_store, evade_calls_lift, evade_calls_build, evade_calls_visit, evade_calls_vecfree };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct EvadeCall {
    EvadeCalled called{};
    uint8_t argument_count{};
    EvadeRef arguments[13]{};
    EvadeRef result{};
};
inline constexpr EvadeCall evade_calls[] = {
    {evade_calls_span, 3, {{evade_craft, 0}, {-1, 1}, {-1, 5}}, {-1, 1}},
    {evade_calls_span, 3, {{evade_craft, 0}, {-1, 1}, {-1, 5}}, {-1, 1}},
    {evade_calls_leave, 1, {{evade_craft, 0}}, {-1, 0}},
    {evade_calls_span, 3, {{evade_craft, 0}, {-1, 1}, {-1, 5}}, {-1, 1}},
    {evade_calls_alloc, 1, {{-1, 114}}, {evade_storage, 0}},
    {evade_calls_compare, 2, {{-1, 16}, {-3, 0}}, {-1, 0}},
    {evade_calls_compare, 2, {{-1, 8}, {-3, 0}}, {-1, 4294967295}},
    {evade_calls_compare, 2, {{-1, 12}, {-3, 0}}, {-1, 4294967295}},
    {evade_calls_compare, 2, {{-1, 14}, {-3, 0}}, {-1, 0}},
    {evade_calls_compare, 2, {{-1, 13}, {-3, 0}}, {-1, 0}},
    {evade_calls_compare, 2, {{-1, 13}, {-3, 0}}, {-1, 0}},
    {evade_calls_ctor, 13, {{evade_storage, 0}, {-1, 12}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 4294967292}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {evade_storage, 0}},
    {evade_calls_qhead, 2, {{evade_craft, 0}, {evade_storage, 0}}, {-1, 0}},
    {evade_calls_span, 3, {{evade_craft, 0}, {-1, 1}, {-1, 5}}, {-1, 1}},
    {evade_calls_alloc, 1, {{-1, 114}}, {evade_storage, 0}},
    {evade_calls_compare, 2, {{-1, 16}, {-3, 0}}, {-1, 0}},
    {evade_calls_compare, 2, {{-1, 8}, {-3, 0}}, {-1, 4294967295}},
    {evade_calls_compare, 2, {{-1, 12}, {-3, 0}}, {-1, 4294967295}},
    {evade_calls_compare, 2, {{-1, 14}, {-3, 0}}, {-1, 0}},
    {evade_calls_compare, 2, {{-1, 13}, {-3, 0}}, {-1, 0}},
    {evade_calls_compare, 2, {{-1, 13}, {-3, 0}}, {-1, 0}},
    {evade_calls_ctor, 13, {{evade_storage, 0}, {-1, 12}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 4294967292}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {evade_storage, 0}},
    {evade_calls_qhead, 2, {{evade_craft, 0}, {evade_storage, 0}}, {-1, 0}},
    {evade_calls_span, 3, {{evade_craft, 0}, {-1, 1}, {-1, 5}}, {-1, 1}},
    {evade_calls_alloc, 1, {{-1, 114}}, {evade_storage, 0}},
    {evade_calls_compare, 2, {{-1, 16}, {-3, 0}}, {-1, 0}},
    {evade_calls_compare, 2, {{-1, 8}, {-3, 0}}, {-1, 4294967295}},
    {evade_calls_compare, 2, {{-1, 12}, {-3, 0}}, {-1, 4294967295}},
    {evade_calls_compare, 2, {{-1, 14}, {-3, 0}}, {-1, 0}},
    {evade_calls_compare, 2, {{-1, 13}, {-3, 0}}, {-1, 0}},
    {evade_calls_compare, 2, {{-1, 13}, {-3, 0}}, {-1, 0}},
    {evade_calls_ctor, 13, {{evade_storage, 0}, {-1, 12}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 4294967295}, {-1, 4294967292}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {evade_storage, 0}},
    {evade_calls_qhead, 2, {{evade_craft, 0}, {evade_storage, 0}}, {-1, 0}},
    {evade_calls_span, 3, {{evade_craft, 0}, {-1, 1}, {-1, 5}}, {-1, 1}},
    {evade_calls_alloc, 1, {{-1, 114}}, {evade_storage, 0}},
    {evade_calls_compare, 2, {{-1, 16}, {-3, 0}}, {-1, 0}},
    {evade_calls_compare, 2, {{-1, 8}, {-3, 0}}, {-1, 4294967295}},
    {evade_calls_compare, 2, {{-1, 12}, {-3, 0}}, {-1, 4294967295}},
    {evade_calls_compare, 2, {{-1, 14}, {-3, 0}}, {-1, 0}},
    {evade_calls_compare, 2, {{-1, 13}, {-3, 0}}, {-1, 0}},
    {evade_calls_compare, 2, {{-1, 13}, {-3, 0}}, {-1, 0}},
    {evade_calls_ctor, 13, {{evade_storage, 0}, {-1, 12}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 4294967292}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {evade_storage, 0}},
    {evade_calls_qhead, 2, {{evade_craft, 0}, {evade_storage, 0}}, {-1, 0}},
    {evade_calls_span, 3, {{evade_craft, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {evade_calls_notify, 2, {{evade_craft, 0}, {-1, 3}}, {-1, 0}},
    {evade_calls_pick, 1, {{evade_craft, 0}}, {-1, 0}},
    {evade_calls_selected, 1, {{evade_craft, 0}}, {-1, 0}},
    {evade_calls_alloc, 1, {{-1, 54}}, {evade_storage, 0}},
    {evade_calls_goal, 3, {{evade_storage, 0}, {evade_order, 0}, {-2, 0}}, {evade_storage, 0}},
    {evade_calls_mark, 2, {{evade_storage, 0}, {-1, 128}}, {-1, 0}},
    {evade_calls_attach, 2, {{evade_order, 0}, {evade_storage, 0}}, {-1, 0}},
    {evade_calls_wait, 2, {{evade_order, 0}, {-1, 49}}, {-1, 0}},
    {evade_calls_span, 3, {{evade_craft, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {evade_calls_flight, 4, {{evade_craft, 0}, {evade_order, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {evade_calls_span, 3, {{evade_craft, 0}, {-1, 1}, {-1, 5}}, {-1, 0}},
    {evade_calls_flight, 4, {{evade_craft, 0}, {evade_order, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
};
// End of reference cases mpqmkkswxj.

// Reference cases, generated: set pvkvjrnrrs, 9 cases. Do not edit by hand.
enum SeekBuffer : int8_t { seek_craft, seek_cargo, seek_credit, seek_other, seek_dead, seek_order, seek_next, seek_follow, seek_storage, seek_visits, seek_scripts, seek_seat, seek_enemy, seek_weapon, seek_bits, seek_definition, seek_match };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SeekRef {
    int8_t buffer{};
    int64_t offset{};
};
struct SeekCase {
    const char* name{};
    SeekRef unit{};
    SeekRef piece{};
    uint32_t reason{};
    uint32_t craft_flags{};
    int8_t craft_stage{};
    int32_t craft_altitude{};
    int32_t craft_position[3]{};
    SeekRef craft_owner{};
    SeekRef craft_definition{};
    SeekRef craft_weapon0{};
    SeekRef craft_weapon1{};
    SeekRef craft_weapon2{};
    SeekRef cargo_credit{};
    SeekRef cargo_node{};
    uint32_t cargo_flags{};
    uint32_t credit_flags{};
    SeekRef credit_owner{};
    uint32_t other_flags{};
    uint8_t order_state{};
    uint32_t order_marks{};
    int32_t order_extra{};
    int32_t order_limit{};
    SeekRef order_next{};
    int32_t order_goal[3]{};
    uint32_t order_pieces{};
    SeekRef order_target{};
    uint32_t next_marks{};
    uint8_t follow_kind{};
    SeekRef follow_target{};
    SeekRef visits_first{};
    SeekRef definition_a{};
    SeekRef definition_b{};
    SeekRef definition_c{};
    SeekRef definition_excluded{};
    SeekRef first{};
    SeekRef end{};
    SeekRef game{};
    uint32_t seed{};
    int32_t result{};
    bool seed_written{};
    uint32_t seed_after{};
    /// Index into seek_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into seek_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr SeekCase seek_cases[] = {
    {"step", {seek_craft, 0}, {seek_order, 0}, 0u, 16777216u, 5, 0, {1000, 20, 2000}, {seek_seat, 0}, {seek_definition, 0}, {seek_weapon, 0}, {seek_weapon, 0}, {seek_weapon, 0}, {-1, 0}, {-1, 0}, 16777216u, 16777216u, {seek_enemy, 0}, 16777216u, 0u, 0u, 0, 0, {-1, 0}, {10, 11, 12}, 4u, {-1, 0}, 0u, 0u, {seek_other, 0}, {seek_other, 0}, {seek_bits, 0}, {seek_bits, 0}, {seek_bits, 0}, {seek_bits, 0}, {seek_scripts, 0}, {seek_scripts, 775}, {seek_match, 0}, 1u, 0, true, 16807u, 0, 1, 0, 10},
    {"found", {seek_craft, 0}, {seek_order, 0}, 0u, 16777216u, 0, 0, {1000, 20, 2000}, {seek_seat, 0}, {seek_definition, 0}, {seek_weapon, 0}, {seek_weapon, 0}, {seek_weapon, 0}, {-1, 0}, {-1, 0}, 16777216u, 16777216u, {seek_enemy, 0}, 16777216u, 1u, 0u, 0, 0, {-1, 0}, {10, 11, 12}, 4u, {-1, 0}, 0u, 0u, {seek_other, 0}, {seek_other, 0}, {seek_bits, 0}, {seek_bits, 0}, {seek_bits, 0}, {seek_bits, 0}, {seek_scripts, 0}, {seek_scripts, 775}, {seek_match, 0}, 1u, 3, false, 0, 1, 2, 10, 9},
    {"no script", {seek_craft, 0}, {seek_order, 0}, 0u, 16777216u, 0, 0, {1000, 20, 2000}, {seek_seat, 0}, {seek_definition, 0}, {seek_weapon, 0}, {seek_weapon, 0}, {seek_weapon, 0}, {-1, 0}, {-1, 0}, 16777216u, 16777216u, {seek_enemy, 0}, 16777216u, 1u, 0u, 0, 0, {-1, 0}, {10, 11, 12}, 4u, {-1, 0}, 0u, 0u, {seek_other, 0}, {seek_other, 0}, {seek_bits, 0}, {seek_bits, 0}, {seek_bits, 0}, {seek_bits, 0}, {seek_scripts, 0}, {seek_scripts, 775}, {seek_match, 0}, 1u, 8, false, 0, 3, 0, 19, 6},
    {"unarmed", {seek_craft, 0}, {seek_order, 0}, 0u, 16777216u, 0, 0, {1000, 20, 2000}, {seek_seat, 0}, {seek_definition, 0}, {seek_weapon, 0}, {seek_weapon, 0}, {seek_weapon, 0}, {-1, 0}, {-1, 0}, 16777216u, 16777216u, {seek_enemy, 0}, 16777216u, 1u, 0u, 0, 0, {-1, 0}, {10, 11, 12}, 4u, {-1, 0}, 0u, 0u, {seek_other, 0}, {seek_other, 0}, {seek_bits, 0}, {seek_bits, 0}, {seek_bits, 0}, {seek_bits, 0}, {seek_scripts, 0}, {seek_scripts, 775}, {seek_match, 0}, 1u, 2, true, 16807u, 3, 2, 25, 8},
    {"armed", {seek_craft, 0}, {seek_order, 0}, 0u, 150994944u, 0, 0, {1000, 20, 2000}, {seek_seat, 0}, {seek_definition, 0}, {seek_weapon, 0}, {seek_weapon, 0}, {seek_weapon, 0}, {-1, 0}, {-1, 0}, 16777216u, 16777216u, {seek_enemy, 0}, 16777216u, 1u, 0u, 0, 0, {-1, 0}, {10, 11, 12}, 4u, {-1, 0}, 0u, 0u, {seek_other, 0}, {seek_other, 0}, {seek_bits, 0}, {seek_bits, 0}, {seek_bits, 0}, {seek_bits, 0}, {seek_scripts, 0}, {seek_scripts, 775}, {seek_match, 0}, 1u, 2, true, 16807u, 5, 2, 33, 9},
    {"turn", {seek_craft, 0}, {seek_order, 0}, 1024u, 16777216u, 0, 0, {1000, 20, 2000}, {seek_seat, 0}, {seek_definition, 0}, {seek_weapon, 0}, {seek_weapon, 0}, {seek_weapon, 0}, {-1, 0}, {-1, 0}, 16777216u, 16777216u, {seek_enemy, 0}, 16777216u, 1u, 0u, 0, 0, {-1, 0}, {0, 0, 0}, 4u, {-1, 0}, 0u, 0u, {seek_other, 0}, {seek_other, 0}, {seek_bits, 0}, {seek_bits, 0}, {seek_bits, 0}, {seek_bits, 0}, {seek_scripts, 0}, {seek_scripts, 775}, {seek_match, 0}, 8192u, 2, true, 1197351989u, 7, 5, 42, 8},
    {"departure", {seek_craft, 0}, {seek_order, 0}, 0u, 16777216u, 0, 0, {1000, 20, 2000}, {seek_seat, 0}, {seek_definition, 0}, {seek_weapon, 0}, {seek_weapon, 0}, {seek_weapon, 0}, {-1, 0}, {-1, 0}, 16777216u, 16777216u, {seek_enemy, 0}, 16777216u, 0u, 0u, 0, 0, {-1, 0}, {10, 11, 12}, 4u, {-1, 0}, 0u, 0u, {seek_other, 0}, {seek_other, 0}, {seek_bits, 0}, {seek_bits, 0}, {seek_bits, 0}, {seek_bits, 0}, {seek_scripts, 0}, {seek_scripts, 775}, {seek_match, 0}, 12345u, 1, true, 207482415u, 12, 3, 50, 1},
    {"formation", {seek_craft, 0}, {seek_order, 0}, 0u, 16777216u, 0, 0, {1000, 20, 2000}, {seek_seat, 0}, {seek_definition, 0}, {seek_weapon, 0}, {seek_weapon, 0}, {seek_weapon, 0}, {-1, 0}, {-1, 0}, 16777216u, 16777216u, {seek_enemy, 0}, 16777216u, 2u, 0u, 0, 0, {-1, 0}, {10, 11, 12}, 4u, {-1, 0}, 0u, 0u, {seek_other, 0}, {seek_other, 0}, {seek_bits, 0}, {seek_bits, 0}, {seek_bits, 0}, {seek_bits, 0}, {seek_scripts, 0}, {seek_scripts, 775}, {seek_match, 0}, 4u, 0, false, 0, 15, 2, 51, 10},
    {"drop squad", {seek_craft, 0}, {seek_order, 0}, 0u, 16777216u, 0, 0, {1000, 20, 2000}, {seek_seat, 0}, {seek_definition, 0}, {seek_weapon, 0}, {seek_weapon, 0}, {seek_weapon, 0}, {-1, 0}, {-1, 0}, 16777216u, 16777216u, {seek_enemy, 0}, 16777216u, 2u, 134217728u, 0, 0, {-1, 0}, {10, 11, 12}, 4u, {-1, 0}, 0u, 0u, {seek_other, 0}, {seek_other, 0}, {seek_bits, 0}, {seek_bits, 0}, {seek_bits, 0}, {seek_bits, 0}, {seek_scripts, 0}, {seek_scripts, 775}, {seek_match, 0}, 4u, 2, true, 67228u, 17, 0, 61, 3},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SeekChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr SeekChange seek_changes[] = {
    {seek_storage, 4, 0x0b},
    {seek_order, 6, 0x00},
    {seek_storage, 4, 0x15},
    {seek_order, 6, 0x1c},
    {seek_order, 7, 0x07},
    {seek_order, 6, 0x1c},
    {seek_order, 7, 0x07},
    {seek_order, 6, 0x1c},
    {seek_order, 7, 0x07},
    {seek_order, 79, 0xc0},
    {seek_order, 80, 0xff},
    {seek_order, 81, 0xff},
    {seek_order, 78, 0x2f},
    {seek_order, 79, 0xee},
    {seek_order, 82, 0x01},
    {seek_order, 93, 0x08},
    {seek_storage, 4, 0x0c},
};
enum SeekCalled : uint8_t { seek_calls_alloc, seek_calls_free, seek_calls_compare, seek_calls_ctor, seek_calls_dtor, seek_calls_qhead, seek_calls_qfront, seek_calls_wait, seek_calls_clear, seek_calls_attach, seek_calls_qchosen, seek_calls_pick, seek_calls_choose, seek_calls_goal, seek_calls_mark, seek_calls_leave, seek_calls_span, seek_calls_flight, seek_calls_notify, seek_calls_selected, seek_calls_target, seek_calls_damage, seek_calls_store, seek_calls_lift, seek_calls_build, seek_calls_visit, seek_calls_vecfree };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SeekCall {
    SeekCalled called{};
    uint8_t argument_count{};
    SeekRef arguments[13]{};
    SeekRef result{};
};
inline constexpr SeekCall seek_calls[] = {
    {seek_calls_alloc, 1, {{-1, 114}}, {seek_storage, 0}},
    {seek_calls_compare, 2, {{-1, 16}, {-3, 0}}, {-1, 0}},
    {seek_calls_compare, 2, {{-1, 8}, {-3, 0}}, {-1, 4294967295}},
    {seek_calls_compare, 2, {{-1, 12}, {-3, 0}}, {-1, 0}},
    {seek_calls_compare, 2, {{-1, 10}, {-3, 0}}, {-1, 4294967295}},
    {seek_calls_compare, 2, {{-1, 11}, {-3, 0}}, {-1, 4294967295}},
    {seek_calls_compare, 2, {{-1, 12}, {-3, 0}}, {-1, 0}},
    {seek_calls_ctor, 13, {{seek_storage, 0}, {-1, 11}, {-1, 0}, {-1, 0}, {-1, 144}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {seek_storage, 0}},
    {seek_calls_qhead, 2, {{seek_craft, 0}, {seek_storage, 0}}, {-1, 0}},
    {seek_calls_wait, 2, {{seek_order, 0}, {-1, 1}}, {-1, 0}},
    {seek_calls_span, 3, {{seek_craft, 0}, {-1, 1}, {-1, 4}}, {-1, 0}},
    {seek_calls_visit, 3, {{seek_craft, 104}, {-1, 4294836224}, {-2, 0}}, {-1, 0}},
    {seek_calls_attach, 2, {{seek_order, 0}, {-1, 0}}, {-1, 0}},
    {seek_calls_choose, 6, {{-2, 0}, {-1, 7}, {seek_craft, 0}, {seek_other, 0}, {-1, 0}, {-1, 0}}, {-1, 3141627}},
    {seek_calls_alloc, 1, {{-1, 114}}, {seek_storage, 0}},
    {seek_calls_ctor, 13, {{seek_storage, 0}, {-1, 21}, {seek_other, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {seek_storage, 0}},
    {seek_calls_qhead, 2, {{seek_craft, 0}, {seek_storage, 0}}, {-1, 0}},
    {seek_calls_vecfree, 3, {{-2, 0}, {seek_visits, 0}, {seek_visits, 4}}, {-1, 0}},
    {seek_calls_free, 1, {{seek_visits, 0}}, {-1, 0}},
    {seek_calls_span, 3, {{seek_craft, 0}, {-1, 1}, {-1, 4}}, {-1, 0}},
    {seek_calls_visit, 3, {{seek_craft, 104}, {-1, 4294836224}, {-2, 0}}, {-1, 0}},
    {seek_calls_attach, 2, {{seek_order, 0}, {-1, 0}}, {-1, 0}},
    {seek_calls_choose, 6, {{-2, 0}, {-1, 7}, {seek_craft, 0}, {seek_other, 0}, {-1, 0}, {-1, 0}}, {-1, 3141627}},
    {seek_calls_vecfree, 3, {{-2, 0}, {seek_visits, 0}, {seek_visits, 4}}, {-1, 0}},
    {seek_calls_free, 1, {{seek_visits, 0}}, {-1, 0}},
    {seek_calls_span, 3, {{seek_craft, 0}, {-1, 1}, {-1, 4}}, {-1, 0}},
    {seek_calls_visit, 3, {{seek_craft, 104}, {-1, 4294836224}, {-2, 0}}, {-1, 0}},
    {seek_calls_alloc, 1, {{-1, 54}}, {seek_storage, 0}},
    {seek_calls_goal, 3, {{seek_storage, 0}, {seek_order, 0}, {-2, 0}}, {seek_storage, 0}},
    {seek_calls_mark, 2, {{seek_storage, 0}, {-1, 128}}, {-1, 0}},
    {seek_calls_attach, 2, {{seek_order, 0}, {seek_storage, 0}}, {-1, 0}},
    {seek_calls_wait, 2, {{seek_order, 0}, {-1, 7}}, {-1, 0}},
    {seek_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {seek_calls_span, 3, {{seek_craft, 0}, {-1, 1}, {-1, 4}}, {-1, 0}},
    {seek_calls_visit, 3, {{seek_craft, 104}, {-1, 4294836224}, {-2, 0}}, {-1, 0}},
    {seek_calls_selected, 1, {{seek_craft, 0}}, {-1, 0}},
    {seek_calls_alloc, 1, {{-1, 54}}, {seek_storage, 0}},
    {seek_calls_goal, 3, {{seek_storage, 0}, {seek_order, 0}, {-2, 0}}, {seek_storage, 0}},
    {seek_calls_mark, 2, {{seek_storage, 0}, {-1, 128}}, {-1, 0}},
    {seek_calls_attach, 2, {{seek_order, 0}, {seek_storage, 0}}, {-1, 0}},
    {seek_calls_wait, 2, {{seek_order, 0}, {-1, 7}}, {-1, 0}},
    {seek_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {seek_calls_span, 3, {{seek_craft, 0}, {-1, 1}, {-1, 4}}, {-1, 0}},
    {seek_calls_visit, 3, {{seek_craft, 104}, {-1, 4294836224}, {-2, 0}}, {-1, 0}},
    {seek_calls_alloc, 1, {{-1, 54}}, {seek_storage, 0}},
    {seek_calls_goal, 3, {{seek_storage, 0}, {seek_order, 0}, {-2, 0}}, {seek_storage, 0}},
    {seek_calls_mark, 2, {{seek_storage, 0}, {-1, 128}}, {-1, 0}},
    {seek_calls_attach, 2, {{seek_order, 0}, {seek_storage, 0}}, {-1, 0}},
    {seek_calls_wait, 2, {{seek_order, 0}, {-1, 8}}, {-1, 0}},
    {seek_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {seek_calls_span, 3, {{seek_craft, 0}, {-1, 1}, {-1, 4}}, {-1, 0}},
    {seek_calls_span, 3, {{seek_craft, 0}, {-1, 1}, {-1, 4}}, {-1, 1}},
    {seek_calls_alloc, 1, {{-1, 114}}, {seek_storage, 0}},
    {seek_calls_compare, 2, {{-1, 16}, {-3, 0}}, {-1, 0}},
    {seek_calls_compare, 2, {{-1, 8}, {-3, 0}}, {-1, 4294967295}},
    {seek_calls_compare, 2, {{-1, 12}, {-3, 0}}, {-1, 4294967295}},
    {seek_calls_compare, 2, {{-1, 14}, {-3, 0}}, {-1, 0}},
    {seek_calls_compare, 2, {{-1, 13}, {-3, 0}}, {-1, 0}},
    {seek_calls_compare, 2, {{-1, 13}, {-3, 0}}, {-1, 0}},
    {seek_calls_ctor, 13, {{seek_storage, 0}, {-1, 12}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 4294967293}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {seek_storage, 0}},
    {seek_calls_qhead, 2, {{seek_craft, 0}, {seek_storage, 0}}, {-1, 0}},
    {seek_calls_span, 3, {{seek_craft, 0}, {-1, 1}, {-1, 4}}, {-1, 1}},
    {seek_calls_leave, 1, {{seek_craft, 0}}, {-1, 0}},
    {seek_calls_clear, 2, {{seek_craft, 0}, {-1, 0}}, {-1, 0}},
};
// End of reference cases pvkvjrnrrs.
// clang-format on

struct World {
    orders::OrderQueueEnv queue{};
    orders::OrderPieceEnv pieces{};
    orders::OrderChoiceHooks choice{};
    orders::OrderChoiceView view{};
    orders::SquadWithdrawHooks withdrawal{};
    orders::SquadSlot squads[1]{};
    int16_t ids[2]{};
    orders::OrderStore slots{};
    uint8_t used[9]{};
    KingdomsUnitDef ground_def{};
    bool build_follow_only{};
    bool first_detach{};
    UnloadCall log[32]{};
    unsigned calls{};
    uint32_t* state{};
    uint32_t at_attach{};
    uint32_t at_lookup{};
    KingdomsUnit* visitor_unit{};

    FlightHooks hooks{};
    KingdomsUnitDef def{};
    KingdomsWeapon weapons[3]{};
    KingdomsPlayer players[2]{};
    KingdomsUnit units[8]{};
    KingdomsOrder orders[9]{};
    FlightGoal goals[4]{};
    unsigned order_count{};
    unsigned goal_count{};
    KingdomsUnit* visit_slots[4]{};
    KingdomsOrder followed{};
    KingdomsOrder next_order{};
    const char* asked[12]{};
    int asked_n = 0;
    int32_t lift = 0;
    int32_t lift_answers[4]{};
    int lift_n = 0;
    int lift_i = 0;
    const KingdomsUnit* lift_subject = nullptr;
    int lift_calls = 0;
    int32_t build = 0;
    int build_calls = 0;
    const KingdomsUnit* build_subject = nullptr;
    int32_t within = 0;
    int32_t within_one = -1;
    int32_t within_mode = -1;
    int32_t queue_result = 0;
    int32_t queue_a = -1;
    int32_t queue_b = -1;
    int32_t queue_c = -1;
    int32_t queue_d = -1;
    uint8_t choose = 0;
    int32_t choose_command = -1;
    KingdomsUnit* choose_other = nullptr;
    bool zero_script = false;
    uint8_t step_id = 11;
    uint8_t formation_id = 12;
    uint8_t guard_id = 13;
    uint8_t repair_id = 14;
    uint8_t vtol_repair_id = 15;
    uint8_t building_id = 16;
    uint8_t help_id = 17;
    uint8_t mobile_id = 18;
    uint8_t vtol_help_id = 19;
    uint8_t vtol_mobile_id = 20;
    uint8_t last_script = 0;
    uint32_t last_subject = 0;
    int32_t last_heading = 0;
    int32_t last_tag = 0;
    int32_t last_span = 0;
    bool saw_goal = false;
    FlightPos draft_goal{};
    int constructs = 0;
    int queue_head = 0;
    int queue_front = 0;
    int destroy_n = 0;
    uint32_t flags_at_attach = 0;
    int attach_n = 0;
    bool attach_null = false;
    int mark_n = 0;
    uint16_t mark_hold = 0;
    int goal_builds = 0;
    FlightPos built_pos{};
    int begin_n = 0;
    int32_t heading_at_begin = 0;
    int32_t begin_third = -1;
    int32_t begin_fourth = -1;
    int leave_n = 0;
    int32_t clear_which = -1;
    int notify_code = -1;
    uint32_t selected = 0;
    KingdomsUnit* targets[3]{};
    int target_n = 0;
    uint32_t target_slots[4]{};
    int32_t damages[3]{};
    int damage_n = 0;
    int store_n = 0;
    uint32_t store_slots[4]{};
    int category_n = 0;
    int32_t category = 0;
    uint32_t category_table = 0;
    uint16_t category_key = 0;
    KingdomsUnit* picked = nullptr;
    bool plant_visit = false;
    FlightPos visit_pos{};
    int32_t visit_radius = 0;
};

World* active = nullptr;
KingdomsGame* game = nullptr;

constexpr UnloadRef storage{unload_storage, 0};
constexpr UnloadRef local{-2, 0};
constexpr UnloadRef current{unload_order, 0};

UnloadRef number(int64_t value) {
    return {-1, static_cast<uint32_t>(value)};
}

UnloadRef token(const KingdomsUnit* unit) {
    if (unit == nullptr)
        return number(0);
    return {static_cast<int8_t>(unit - active->units), 0};
}

void trace(UnloadCalled which, std::initializer_list<UnloadRef> args) {
    OA_CHECK(active->calls < 32);
    if (active->calls >= 32)
        return;
    UnloadCall& event = active->log[active->calls++];
    event.called = which;
    event.argument_count = static_cast<uint8_t>(args.size());
    std::copy(args.begin(), args.end(), event.arguments);
}

World& from(void* context) {
    return *static_cast<World*>(context);
}

uint8_t named_script(void* context, const char* name) {
    World& world = from(context);
    if (world.asked_n < 12)
        world.asked[world.asked_n++] = name;
    if (std::strcmp(name, "VTOL_StepOut") == 0)
        return world.step_id;
    if (std::strcmp(name, "VTOL_Move_Formation") == 0)
        return world.formation_id;
    if (std::strcmp(name, "VTOL_SEEKGUARD") == 0)
        return world.guard_id;
    if (std::strcmp(name, "RepairUnit") == 0)
        return world.repair_id;
    if (std::strcmp(name, "VTOL_RepairUnit") == 0)
        return world.vtol_repair_id;
    if (std::strcmp(name, "BuildingBuild") == 0)
        return world.building_id;
    if (std::strcmp(name, "HelpBuild") == 0)
        return world.help_id;
    if (std::strcmp(name, "MobileBuild") == 0)
        return world.mobile_id;
    if (std::strcmp(name, "VTOL_HelpBuild") == 0)
        return world.vtol_help_id;
    if (std::strcmp(name, "VTOL_MobileBuild") == 0)
        return world.vtol_mobile_id;
    return 0;
}

uint8_t on_script(void* context, const char* name) {
    const uint8_t script = named_script(context, name);
    trace(unload_calls_compare, {number(script)});
    if (active->state != nullptr)
        active->at_lookup = *active->state;
    return script;
}

} // namespace

// The test supplies the other order units' entry points. The queue's
// constructor writes just its script byte, leaving the draft visible here.
namespace oa::kingdoms::sim::orders {

KingdomsOrder& order_construct(
    KingdomsOrder& order,
    uint8_t kind,
    KingdomsUnit* target,
    const int32_t* pos,
    int32_t count,
    int32_t extra,
    int32_t limit,
    int32_t a,
    int32_t b,
    int32_t c,
    int32_t d,
    int32_t e,
    int32_t f,
    OrderQueueEnv& env
) noexcept {
    World& world = *active;
    OA_CHECK(&env == &world.queue);
    OA_CHECK(&order == &world.orders[1]);
    world.constructs++;
    world.last_script = kind;
    world.last_subject = target == nullptr ? 0 : target->slot_index;
    world.last_heading = count;
    world.last_tag = extra;
    world.last_span = limit;
    world.saw_goal = pos != nullptr;
    UnloadRef point = number(0);
    if (pos != nullptr) {
        world.draft_goal = {pos[0], pos[1], pos[2]};
        point = {world.followed.kind != 0 ? unload_follow : unload_order, 34};
    }
    trace(
        unload_calls_ctor,
        {storage,
         number(kind),
         token(target),
         point,
         number(count),
         number(extra),
         number(limit),
         number(a),
         number(b),
         number(c),
         number(d),
         number(e),
         number(f)}
    );
    order.kind = world.zero_script ? 0 : kind;
    return order;
}

void order_destroy(KingdomsOrder& order, OrderQueueEnv& env) noexcept {
    OA_CHECK(&order == &active->orders[1] && &env == &active->queue);
    trace(unload_calls_dtor, {storage});
    active->destroy_n++;
}

void order_queue_at_head(KingdomsUnit& unit, KingdomsOrder* order, OrderQueueEnv& env) noexcept {
    OA_CHECK(order == &active->orders[1] && &env == &active->queue);
    trace(unload_calls_qhead, {token(&unit), storage});
    active->queue_head++;
}

void order_queue_front_or_drop(
    KingdomsUnit& unit, KingdomsOrder* order, OrderQueueEnv& env
) noexcept {
    OA_CHECK(order == &active->orders[1] && &env == &active->queue);
    trace(unload_calls_qfront, {token(&unit), storage});
    active->queue_front++;
}

void sim_drop_order_pieces(KingdomsUnit& unit, uint32_t flag, OrderPieceEnv& env) {
    OA_CHECK(&env == &active->pieces);
    trace(unload_calls_clear, {token(&unit), number(flag)});
    active->clear_which = static_cast<int32_t>(flag);
}

void sim_withdraw_listed_unit(
    const KingdomsUnit* unit,
    const KingdomsUnitDef* def,
    const KingdomsPlayer* seat,
    SquadSlot* slots,
    const SquadWithdrawHooks& hooks
) {
    OA_CHECK(def == &active->def && seat == &active->players[0]);
    OA_CHECK(slots == active->squads && &hooks == &active->withdrawal);
    trace(unload_calls_leave, {token(unit)});
    active->leave_n++;
}

int32_t sim_queue_chosen_order(
    KingdomsUnit& unit,
    KingdomsUnit& other,
    int32_t a,
    const int32_t* pos,
    int32_t c,
    int32_t d,
    OrderQueueEnv& env
) noexcept {
    OA_CHECK(&env == &active->queue && pos == nullptr);
    trace(
        unload_calls_qchosen,
        {token(&unit), token(&other), number(a), number(0), number(c), number(d)}
    );
    active->queue_a = a;
    active->queue_b = pos != nullptr;
    active->queue_c = c;
    active->queue_d = d;
    return active->queue_result;
}

uint32_t order_pick_nearby_builder(KingdomsUnit& unit, OrderQueueEnv& env) noexcept {
    OA_CHECK(&env == &active->queue);
    trace(unload_calls_pick, {token(&unit)});
    return active->picked == nullptr ? 0 : active->picked->slot_index;
}

uint8_t sim_choose_order_script(
    const OrderChoiceHooks& hooks,
    const KingdomsGame& match,
    const OrderChoiceView& view,
    uint8_t assist,
    uint32_t command,
    KingdomsUnit& unit,
    KingdomsUnit* other,
    const OrderPoint* point,
    uint32_t skip
) noexcept {
    OA_CHECK(&match == game && &hooks == &active->choice && &view == &active->view);
    OA_CHECK(assist == 0 && point == nullptr);
    trace(
        unload_calls_choose,
        {local, number(command), token(&unit), token(other), number(0), number(skip)}
    );
    active->choose_command = static_cast<int32_t>(command);
    active->choose_other = other;
    return active->choose;
}

int32_t can_repair_target(
    const KingdomsUnit& unit,
    const KingdomsUnitDef& def,
    const KingdomsPlayer& seat,
    const KingdomsUnit* subject,
    const KingdomsUnitDef* target_def,
    const KingdomsPlayer* target_seat,
    uint8_t sea
) noexcept {
    OA_CHECK(&def == &active->def && &seat == &active->players[0] && sea == 7);
    OA_CHECK((subject == nullptr) == (target_def == nullptr));
    OA_CHECK((subject == nullptr) == (target_seat == nullptr));
    trace(unload_calls_lift, {token(&unit), token(subject)});
    World& world = *active;
    world.lift_calls++;
    world.lift_subject = subject;
    if (world.lift_i < world.lift_n)
        return world.lift_answers[world.lift_i++];
    return world.lift;
}

int32_t unfinished_build_target(
    const KingdomsUnit& unit,
    const KingdomsUnitDef& def,
    const KingdomsPlayer& seat,
    const KingdomsUnit* subject,
    const KingdomsPlayer* target_seat,
    std::span<const int16_t> ids
) noexcept {
    OA_CHECK(&def == &active->def && &seat == &active->players[0] && ids.data() == active->ids);
    OA_CHECK((subject == nullptr) == (target_seat == nullptr));
    trace(unload_calls_build, {token(&unit), token(subject)});
    active->build_calls++;
    active->build_subject = subject;
    return subject == &active->units[1] && active->build_follow_only ? 0 : active->build;
}

} // namespace oa::kingdoms::sim::orders

namespace {

void on_goal(void* context, FlightGoal&, const FlightPos& pos, KingdomsOrder&) {
    World& world = from(context);
    trace(unload_calls_goal, {storage, current, local});
    world.goal_builds += 1;
    world.built_pos = pos;
}

void on_mark(void* context, FlightGoal& goal, uint16_t hold) {
    World& world = from(context);
    world.mark_n += 1;
    world.mark_hold = hold;
    OA_CHECK(&goal == &world.goals[0]);
    trace(unload_calls_mark, {storage, number(hold)});
}

void on_attach(void* context, KingdomsOrder& order, FlightGoal* goal) {
    World& world = from(context);
    trace(unload_calls_attach, {current, goal ? storage : number(0)});
    if (world.state != nullptr)
        world.at_attach = *world.state;
    if (world.attach_n == 0)
        world.first_detach = goal == nullptr;
    world.attach_n += 1;
    world.flags_at_attach = order.pieces;
    world.attach_null = goal == nullptr;
}

void on_begin(
    void* context, KingdomsUnit& unit, KingdomsOrder& order, int32_t third, int32_t fourth
) {
    trace(unload_calls_flight, {token(&unit), current, number(third), number(fourth)});
    World& world = from(context);
    world.begin_n += 1;
    world.heading_at_begin = order.count;
    world.begin_third = third;
    world.begin_fourth = fourth;
}

int32_t on_within(void* context, KingdomsUnit& unit, int32_t one, int32_t mode) {
    trace(unload_calls_span, {token(&unit), number(one), number(mode)});
    World& world = from(context);
    world.within_one = one;
    world.within_mode = mode;
    return world.within;
}

void on_notify(void* context, KingdomsUnit& unit, int32_t code) {
    trace(unload_calls_notify, {token(&unit), number(code)});
    from(context).notify_code = code;
}

uint32_t on_selected(void* context, KingdomsUnit& unit) {
    trace(unload_calls_selected, {token(&unit)});
    return from(context).selected;
}

KingdomsUnit* on_target(void* context, KingdomsUnit& unit, uint32_t slot) {
    trace(unload_calls_target, {token(&unit), number(slot)});
    World& world = from(context);
    if (world.target_n < 4)
        world.target_slots[world.target_n++] = slot;
    if (slot >= 3)
        return nullptr;
    return world.targets[slot];
}

int32_t on_damage(void* context, KingdomsUnit& unit, KingdomsUnit& other, uint32_t slot) {
    trace(unload_calls_damage, {token(&unit), token(&other), number(slot)});
    World& world = from(context);
    world.damage_n += 1;
    if (slot >= 3)
        return 0;
    return world.damages[slot];
}

void on_store(void* context, KingdomsUnit& unit, KingdomsUnit& other, uint32_t slot) {
    trace(unload_calls_store, {token(&unit), token(&other), number(slot)});
    World& world = from(context);
    if (world.store_n < 4)
        world.store_slots[world.store_n++] = slot;
}

void on_visit(
    void* context,
    const FlightPos& pos,
    int32_t radius,
    void (*visitor)(GroundSearch&, KingdomsUnit&),
    GroundSearch& search
) {
    World& world = from(context);
    trace(unload_calls_visit, {{unload_craft, 104}, number(radius), local});
    world.visit_pos = pos;
    world.visit_radius = radius;
    OA_CHECK(visitor == sim_push_ground_unit);
    if (world.state != nullptr)
        OA_CHECK(search.sight_distance() == -2);
    if (world.plant_visit) {
        auto& unit = world.visitor_unit != nullptr ? *world.visitor_unit : world.units[5];
        visitor(search, unit);
    }
}

KingdomsUnit* on_unit(void* context, uint32_t ref) {
    World& world = from(context);
    if (ref == 0)
        return nullptr;
    for (KingdomsUnit& unit : world.units) {
        if (unit.slot_index == ref)
            return &unit;
    }
    return nullptr;
}

const KingdomsUnitDef* on_def(void* context, const KingdomsUnit& unit) {
    if (&unit != &from(context).units[0])
        return &from(context).ground_def;
    return &from(context).def;
}

KingdomsPlayer* on_player(void* context, uint32_t ref) {
    World& world = from(context);
    if (ref == 1)
        return &world.players[0];
    if (ref == 2)
        return &world.players[1];
    return nullptr;
}

const KingdomsWeapon* on_weapon(void* context, uint32_t ref) {
    World& world = from(context);
    if (ref == 0 || ref > 3)
        return nullptr;
    return &world.weapons[ref - 1];
}

KingdomsOrder* on_order(void* context, uint32_t ref) {
    World& world = from(context);
    if (ref == 1)
        return &world.followed;
    if (ref == 2)
        return &world.next_order;
    return nullptr;
}

uint32_t on_ref(void* context, const KingdomsUnit& unit) {
    (void)context;
    return unit.slot_index;
}

int32_t on_category(void* context, uint32_t table, uint16_t key) {
    World& world = from(context);
    world.category_n += 1;
    world.category_table = table;
    world.category_key = key;
    if (table == 0)
        return 0;
    return world.category;
}

void bind(World& world) {
    FlightHooks& hooks = world.hooks;
    hooks.context = &world;
    hooks.script_id_of = on_script;
    hooks.construct_goal = on_goal;
    hooks.mark_goal = on_mark;
    hooks.attach_goal = on_attach;
    hooks.begin_flight = on_begin;
    hooks.within_span = on_within;
    hooks.weapon_notify = on_notify;
    hooks.selected_weapon = on_selected;
    hooks.weapon_target = on_target;
    hooks.weapon_damage = on_damage;
    hooks.store_target = on_store;
    hooks.visit_ground = on_visit;
    hooks.unit_from_ref = on_unit;
    hooks.credit_at = [](void* context, uint32_t credit) {
        OA_CHECK(credit != 0);
        return on_unit(context, credit - 1);
    };
    hooks.definition_of = on_def;
    hooks.player_from_ref = on_player;
    hooks.weapon_from_ref = on_weapon;
    hooks.order_from_ref = on_order;
    hooks.unit_ref = on_ref;
    hooks.category_bit = on_category;
}

void wipe() {
    const FlightHooks hooks = active->hooks;
    *active = {};
    active->hooks = hooks;
    active->step_id = 11;
    active->formation_id = 12;
    active->guard_id = 13;
    active->repair_id = 14;
    active->vtol_repair_id = 15;
    active->building_id = 16;
    active->help_id = 17;
    active->mobile_id = 18;
    active->vtol_help_id = 19;
    active->vtol_mobile_id = 20;
    active->def.trait_flags = k_fly;
    active->def.sight_distance = 2;
    active->players[0].index = 1;
    active->players[1].index = 2;
    active->clear_which = -1;
    active->notify_code = -1;
    active->within_one = -1;
    active->within_mode = -1;
    for (int slot = 0; slot < 3; ++slot)
        active->weapons[slot].range = 1;
}

FlightStore open_store() {
    FlightStore store{};
    active->queue.game = game;
    active->queue.choice_hooks = &active->choice;
    active->queue.choice_view = &active->view;
    active->queue.orders = &active->slots;
    active->slots = {active->orders, active->used, 9, 0};
    store.queue = &active->queue;
    store.pieces = &active->pieces;
    store.withdrawal = &active->withdrawal;
    store.squads = active->squads;
    store.sea_level = 7;
    store.build_ids = active->ids;
    store.reserve_order = [](orders::OrderQueueEnv& queue) {
        OA_CHECK(&queue == &active->queue);
        OA_CHECK(active->order_count == 0 && active->used[1] == 0);
        ++active->order_count;
        active->used[1] = 1;
        return &active->orders[1];
    };
    store.reserve_goal = [](orders::OrderQueueEnv& queue) {
        OA_CHECK(&queue == &active->queue);
        OA_CHECK(active->goal_count == 0);
        ++active->goal_count;
        return &active->goals[0];
    };
    store.visited = active->visit_slots;
    store.visit_capacity = 4;
    return store;
}

void set_altitude(KingdomsUnit& unit, int32_t value) {
    static_assert(sizeof unit.block_after_sight == sizeof value);
    std::memcpy(unit.block_after_sight, &value, sizeof value);
}

void set_stage(KingdomsUnit& unit, int8_t value) {
    unit.stage = value;
}

KingdomsUnit& craft() {
    return active->units[0];
}

void ready_craft() {
    KingdomsUnit& unit = craft();
    unit = {};
    unit.flags = k_alive;
    unit.motion = 1;
    unit.slot_index = 1;
    unit.seat = 1;
    unit.footprint_x = 2;
    unit.pos_x = 1000;
    unit.pos_y = 20;
    unit.pos_z = 2000;
    set_stage(unit, 0);
}

KingdomsUnit& cargo_unit() {
    return active->units[1];
}

void ready_cargo() {
    KingdomsUnit& unit = cargo_unit();
    unit = {};
    unit.flags = k_alive;
    unit.slot_index = 2;
    unit.seat = 2;
    unit.pos_x = 10;
    unit.pos_y = 11;
    unit.pos_z = 12;
}

KingdomsOrder cargo_order() {
    KingdomsOrder order{};
    order.target = 2;
    order.kind = 9;
    return order;
}

bool named(int index, const char* name) {
    return index < active->asked_n && std::strcmp(active->asked[index], name) == 0;
}

void check_guard() {
    wipe();
    ready_craft();
    ready_cargo();
    KingdomsOrder order = cargo_order();
    order.next = 2;
    uint32_t state = 1;
    FlightStore store = open_store();
    OA_CHECK(
        sim_order_vtol_unload(craft(), order, 0x208u, *game, state, store, active->hooks) == 5
    );
    OA_CHECK(active->constructs == 0);

    wipe();
    ready_craft();
    ready_cargo();
    order = cargo_order();
    store = open_store();
    state = 1;
    OA_CHECK(
        sim_order_vtol_unload(craft(), order, 0x208u, *game, state, store, active->hooks) == 5
    );
    OA_CHECK(active->queue_front == 1);
    OA_CHECK(active->queue_head == 0);
    OA_CHECK(active->last_script == 13);
    OA_CHECK(active->last_subject == 2);
    OA_CHECK(active->saw_goal);
    OA_CHECK(active->draft_goal.x == 0 && active->draft_goal.y == 0 && active->draft_goal.z == 0);

    wipe();
    ready_craft();
    order = {};
    store = open_store();
    state = 1;
    OA_CHECK(sim_order_vtol_unload(craft(), order, 0, *game, state, store, active->hooks) == 5);
    OA_CHECK(active->last_subject == 0);

    wipe();
    ready_craft();
    ready_cargo();
    cargo_unit().flags = k_alive | k_dropped;
    order = cargo_order();
    store = open_store();
    state = 1;
    OA_CHECK(sim_order_vtol_unload(craft(), order, 0, *game, state, store, active->hooks) == 5);
    OA_CHECK(active->last_subject == 0);

    wipe();
    ready_craft();
    ready_cargo();
    order = cargo_order();
    active->guard_id = 0;
    store = open_store();
    state = 1;
    OA_CHECK(
        sim_order_vtol_unload(craft(), order, 0x208u, *game, state, store, active->hooks) == 5
    );
    OA_CHECK(active->destroy_n == 1);
    OA_CHECK(active->used[1] == 0);
    OA_CHECK(active->queue_front == 0);
}

void check_step_and_span() {
    wipe();
    ready_craft();
    ready_cargo();
    KingdomsOrder order = cargo_order();
    order.state = 1;
    set_stage(craft(), 5);
    uint32_t state = 15;
    FlightStore store = open_store();
    OA_CHECK(sim_order_vtol_unload(craft(), order, 0, *game, state, store, active->hooks) == 0);
    OA_CHECK(active->last_script == 11);
    OA_CHECK(active->last_heading == 32);
    OA_CHECK(active->last_subject == 0);
    OA_CHECK(!active->saw_goal);
    OA_CHECK(active->queue_head == 1);
    OA_CHECK(order.wake_tick == 1);
    OA_CHECK(craft().footprint_x == 2);

    wipe();
    ready_craft();
    ready_cargo();
    order = cargo_order();
    order.state = 1;
    set_stage(craft(), 5);
    craft().footprint_x = 3;
    state = 1;
    store = open_store();
    OA_CHECK(sim_order_vtol_unload(craft(), order, 0, *game, state, store, active->hooks) == 0);
    OA_CHECK(active->last_heading == 160);

    wipe();
    ready_craft();
    ready_cargo();
    order = cargo_order();
    order.state = 1;
    set_stage(craft(), 4);
    state = 15;
    store = open_store();
    active->within = 0;
    OA_CHECK(sim_order_vtol_unload(craft(), order, 0, *game, state, store, active->hooks) == 1);
    OA_CHECK(active->constructs == 0);
    OA_CHECK(active->notify_code == 3);

    wipe();
    ready_craft();
    ready_cargo();
    order = cargo_order();
    order.state = 0;
    set_stage(craft(), 5);
    state = 15;
    store = open_store();
    active->within = 0;
    order.count = 99;
    OA_CHECK(sim_order_vtol_unload(craft(), order, 0, *game, state, store, active->hooks) == 1);
    OA_CHECK(active->constructs == 0);
    OA_CHECK(active->begin_n == 1);

    wipe();
    ready_craft();
    ready_cargo();
    order = cargo_order();
    order.state = 1;
    set_stage(craft(), -1);
    state = 15;
    store = open_store();
    active->within = 1;
    OA_CHECK(sim_order_vtol_unload(craft(), order, 0, *game, state, store, active->hooks) == 0);
    OA_CHECK(active->last_script == 12);
    OA_CHECK(active->last_span == -3);
    OA_CHECK(active->within_one == 1);
    OA_CHECK(active->within_mode == 4);
    OA_CHECK((order.marks & k_span_bit) != 0);

    wipe();
    ready_craft();
    ready_cargo();
    order = cargo_order();
    order.state = 1;
    order.marks = 0x08000000u;
    state = 4;
    store = open_store();
    active->within = 1;
    OA_CHECK(sim_order_vtol_unload(craft(), order, 0, *game, state, store, active->hooks) == 2);
    OA_CHECK(active->leave_n == 1);
    OA_CHECK(active->clear_which == 0);
    OA_CHECK(active->constructs == 0);

    wipe();
    ready_craft();
    ready_cargo();
    order = cargo_order();
    order.state = 1;
    order.marks = 0x08000000u;
    state = 1;
    store = open_store();
    active->within = 1;
    OA_CHECK(sim_order_vtol_unload(craft(), order, 0, *game, state, store, active->hooks) == 0);
    OA_CHECK(active->leave_n == 0);
    OA_CHECK(active->last_span == -3);

    wipe();
    ready_craft();
    ready_cargo();
    order = cargo_order();
    order.state = 1;
    active->formation_id = 0;
    state = 1;
    store = open_store();
    active->within = 1;
    OA_CHECK(sim_order_vtol_unload(craft(), order, 0, *game, state, store, active->hooks) == 7);
    OA_CHECK(active->destroy_n == 1);
    OA_CHECK(active->used[1] == 0);

    wipe();
    ready_craft();
    ready_cargo();
    order = cargo_order();
    order.state = 1;
    active->step_id = 0;
    set_stage(craft(), 5);
    state = 15;
    store = open_store();
    OA_CHECK(sim_order_vtol_unload(craft(), order, 0, *game, state, store, active->hooks) == 8);
    OA_CHECK(active->destroy_n == 1);
    OA_CHECK(active->used[1] == 0);
    OA_CHECK(order.wake_tick == 0);
}

void check_phases() {
    wipe();
    ready_craft();
    ready_cargo();
    KingdomsOrder order = cargo_order();
    order.count = 99;
    uint32_t state = 1;
    FlightStore store = open_store();
    active->within = 0;
    OA_CHECK(sim_order_vtol_unload(craft(), order, 0, *game, state, store, active->hooks) == 1);
    OA_CHECK(active->heading_at_begin == 99);
    OA_CHECK(active->begin_third == 0 && active->begin_fourth == 0);
    OA_CHECK(order.count == 16807);
    OA_CHECK(order.extra == 1);
    OA_CHECK(order.pos_x == 10 && order.pos_y == 11 && order.pos_z == 12);

    wipe();
    ready_craft();
    ready_cargo();
    order = cargo_order();
    state = 2;
    store = open_store();
    active->within = 0;
    OA_CHECK(sim_order_vtol_unload(craft(), order, 0, *game, state, store, active->hooks) == 1);
    OA_CHECK(order.count == 33614);
    OA_CHECK(order.extra == 0);

    wipe();
    ready_craft();
    ready_cargo();
    craft().motion = 0;
    order = cargo_order();
    state = 1;
    store = open_store();
    active->within = 0;
    OA_CHECK(sim_order_vtol_unload(craft(), order, 0, *game, state, store, active->hooks) == 7);
    OA_CHECK(active->begin_n == 0);

    wipe();
    ready_craft();
    ready_cargo();
    active->def.trait_flags = 0;
    order = cargo_order();
    state = 1;
    store = open_store();
    active->within = 0;
    OA_CHECK(sim_order_vtol_unload(craft(), order, 0, *game, state, store, active->hooks) == 7);

    wipe();
    ready_craft();
    ready_cargo();
    order = cargo_order();
    order.state = 1;
    order.marks = 0x08000000u;
    state = 10;
    store = open_store();
    active->within = 0;
    OA_CHECK(sim_order_vtol_unload(craft(), order, 0, *game, state, store, active->hooks) == 1);
    OA_CHECK(order.marks == 0);
    OA_CHECK(active->notify_code == 3);

    wipe();
    ready_craft();
    ready_cargo();
    order = cargo_order();
    order.state = 1;
    order.marks = 0x08000000u;
    state = 1;
    store = open_store();
    active->within = 0;
    OA_CHECK(sim_order_vtol_unload(craft(), order, 0, *game, state, store, active->hooks) == 1);
    OA_CHECK(order.marks == 0x08000000u);

    wipe();
    ready_craft();
    ready_cargo();
    order = cargo_order();
    order.state = 9;
    state = 1;
    store = open_store();
    active->within = 0;
    OA_CHECK(sim_order_vtol_unload(craft(), order, 0, *game, state, store, active->hooks) == 7);
}

void arm_three() {
    craft().flags |= k_fire;
    for (int slot = 0; slot < 3; ++slot) {
        craft().weapons[slot].weapon = static_cast<uint32_t>(slot + 1);
        craft().weapons[slot].flags = static_cast<uint16_t>(k_attached);
        active->weapons[slot].range = 1;
        active->weapons[slot].flags = 0;
    }
}

void check_weapons() {
    wipe();
    ready_craft();
    ready_cargo();
    cargo_unit().credit_unit = k_attacker_credit;
    active->units[2] = {};
    active->units[2].flags = k_alive;
    active->units[2].slot_index = 3;
    active->units[2].seat = 2;
    active->units[2].type_index = 6;
    KingdomsOrder order = cargo_order();
    order.state = 2;
    order.pieces = 0x11;
    uint32_t state = 1;
    FlightStore store = open_store();
    active->within = 0;
    active->queue_result = 1;
    OA_CHECK(sim_order_vtol_unload(craft(), order, 0x10u, *game, state, store, active->hooks) == 3);
    OA_CHECK(order.pieces == 0);
    OA_CHECK(active->queue_a == 1 && active->queue_b == 0);
    OA_CHECK(active->queue_c == 0 && active->queue_d == 0);
    OA_CHECK(active->lift_calls == 0);

    wipe();
    ready_craft();
    ready_cargo();
    cargo_unit().credit_unit = k_attacker_credit;
    active->units[2] = {};
    active->units[2].flags = k_alive;
    active->units[2].slot_index = 3;
    active->units[2].seat = 2;
    active->players[1].allied[1] = 1;
    order = cargo_order();
    order.state = 2;
    state = 1;
    store = open_store();
    active->within = 0;
    active->queue_result = 1;
    OA_CHECK(sim_order_vtol_unload(craft(), order, 0x10u, *game, state, store, active->hooks) == 2);
    OA_CHECK(active->queue_a == -1);

    wipe();
    ready_craft();
    ready_cargo();
    cargo_unit().credit_unit = k_attacker_credit;
    active->units[2] = {};
    active->units[2].flags = k_alive;
    active->units[2].slot_index = 3;
    active->units[2].seat = 2;
    order = cargo_order();
    order.state = 2;
    state = 1;
    store = open_store();
    active->within = 0;
    active->queue_result = 1;
    OA_CHECK(sim_order_vtol_unload(craft(), order, 0, *game, state, store, active->hooks) == 2);
    OA_CHECK(active->queue_a == -1);

    wipe();
    ready_craft();
    ready_cargo();
    cargo_unit().credit_unit = k_attacker_credit;
    active->units[2] = {};
    active->units[2].flags = k_alive;
    active->units[2].slot_index = 3;
    active->units[2].seat = 2;
    active->units[2].type_index = 6;
    active->def.no_target = 44;
    active->category = 1;
    order = cargo_order();
    order.state = 2;
    state = 1;
    store = open_store();
    active->within = 0;
    active->queue_result = 1;
    OA_CHECK(sim_order_vtol_unload(craft(), order, 0x10u, *game, state, store, active->hooks) == 2);
    OA_CHECK(active->category_table == 44);
    OA_CHECK(active->category_key == 6);
    OA_CHECK(active->queue_a == -1);

    wipe();
    ready_craft();
    ready_cargo();
    cargo_unit().credit_unit = k_attacker_credit;
    active->units[2] = {};
    active->units[2].flags = k_alive;
    active->units[2].slot_index = 3;
    active->units[2].seat = 2;
    arm_three();
    order = cargo_order();
    order.state = 2;
    state = 1;
    store = open_store();
    active->within = 0;
    active->queue_result = 0;
    OA_CHECK(sim_order_vtol_unload(craft(), order, 0x10u, *game, state, store, active->hooks) == 2);
    OA_CHECK(active->target_n == 3);
    OA_CHECK(active->target_slots[0] == 0 && active->target_slots[1] == 1);
    OA_CHECK(active->target_slots[2] == 2);
    OA_CHECK(active->store_n == 3);

    wipe();
    ready_craft();
    ready_cargo();
    cargo_unit().credit_unit = k_attacker_credit;
    active->units[2] = {};
    active->units[2].flags = k_alive;
    active->units[2].slot_index = 3;
    active->units[2].seat = 2;
    arm_three();
    craft().weapons[0].flags = 0;
    active->weapons[1].flags = k_command;
    active->units[4] = {};
    active->units[4].flags = k_alive;
    active->units[4].slot_index = 5;
    active->units[4].type_index = 8;
    active->targets[2] = &active->units[4];
    active->damages[2] = 3;
    active->def.bad_target_special = 70;
    active->category = 0;
    order = cargo_order();
    order.state = 2;
    state = 1;
    store = open_store();
    active->within = 0;
    OA_CHECK(sim_order_vtol_unload(craft(), order, 0x10u, *game, state, store, active->hooks) == 2);
    OA_CHECK(active->target_n == 1);
    OA_CHECK(active->target_slots[0] == 2);
    OA_CHECK(active->store_n == 0);
    OA_CHECK(active->category_table == 70);
    OA_CHECK(active->category_key == 8);

    wipe();
    ready_craft();
    ready_cargo();
    cargo_unit().credit_unit = k_attacker_credit;
    active->units[2] = {};
    active->units[2].flags = k_alive;
    active->units[2].slot_index = 3;
    active->units[2].seat = 2;
    arm_three();
    craft().weapons[0].weapon = 0;
    craft().weapons[1].weapon = 0;
    active->units[4] = {};
    active->units[4].flags = k_alive;
    active->units[4].type_index = 8;
    active->targets[2] = &active->units[4];
    active->damages[2] = 3;
    active->category = 1;
    active->def.bad_target_special = 70;
    order = cargo_order();
    order.state = 2;
    state = 1;
    store = open_store();
    active->within = 0;
    OA_CHECK(sim_order_vtol_unload(craft(), order, 0x10u, *game, state, store, active->hooks) == 2);
    OA_CHECK(active->store_n == 1);
    OA_CHECK(active->store_slots[0] == 2);

    wipe();
    ready_craft();
    ready_cargo();
    cargo_unit().credit_unit = k_attacker_credit;
    active->units[2] = {};
    active->units[2].flags = k_alive;
    active->units[2].slot_index = 3;
    active->units[2].seat = 2;
    arm_three();
    craft().weapons[0].weapon = 0;
    craft().weapons[1].weapon = 0;
    active->units[4] = {};
    active->units[4].flags = k_alive | k_dropped;
    active->targets[2] = &active->units[4];
    order = cargo_order();
    order.state = 2;
    state = 1;
    store = open_store();
    active->within = 0;
    OA_CHECK(sim_order_vtol_unload(craft(), order, 0x10u, *game, state, store, active->hooks) == 2);
    OA_CHECK(active->damage_n == 0);
    OA_CHECK(active->store_n == 1);

    wipe();
    ready_craft();
    ready_cargo();
    cargo_unit().credit_unit = k_attacker_credit;
    active->units[2] = {};
    active->units[2].flags = k_alive;
    active->units[2].slot_index = 3;
    active->units[2].seat = 2;
    arm_three();
    active->def.trait_flags = k_fly | k_weapons;
    craft().flags |= 1u << 30;
    order = cargo_order();
    order.state = 2;
    state = 1;
    store = open_store();
    active->within = 0;
    OA_CHECK(sim_order_vtol_unload(craft(), order, 0x10u, *game, state, store, active->hooks) == 2);
    OA_CHECK(active->target_n == 1);
    OA_CHECK(active->target_slots[0] == 1);

    wipe();
    ready_craft();
    ready_cargo();
    cargo_unit().credit_unit = k_attacker_credit;
    active->units[2] = {};
    active->units[2].flags = k_alive;
    active->units[2].slot_index = 3;
    active->units[2].seat = 2;
    arm_three();
    active->def.trait_flags = k_fly | k_weapons;
    craft().flags |= k_select;
    order = cargo_order();
    order.state = 2;
    state = 1;
    store = open_store();
    active->within = 0;
    OA_CHECK(sim_order_vtol_unload(craft(), order, 0x10u, *game, state, store, active->hooks) == 2);
    OA_CHECK(active->target_n == 3);

    wipe();
    ready_craft();
    ready_cargo();
    cargo_unit().credit_unit = k_attacker_credit;
    active->units[2] = {};
    active->units[2].flags = k_alive;
    active->units[2].slot_index = 3;
    active->units[2].seat = 2;
    order = cargo_order();
    order.state = 2;
    state = 1;
    store = open_store();
    active->within = 0;
    OA_CHECK(sim_order_vtol_unload(craft(), order, 0x10u, *game, state, store, active->hooks) == 2);
    OA_CHECK(active->target_n == 0);
}

void check_follow() {
    wipe();
    ready_craft();
    ready_cargo();
    cargo_unit().node_list = 1;
    active->followed.kind = 14;
    active->followed.marks = 0x00080000u;
    active->followed.target = 1;
    active->followed.pos_x = 70;
    KingdomsOrder order = cargo_order();
    order.state = 2;
    uint32_t state = 1;
    FlightStore store = open_store();
    active->within = 0;
    OA_CHECK(sim_order_vtol_unload(craft(), order, 0, *game, state, store, active->hooks) == 2);
    OA_CHECK(active->asked_n == 0);
    OA_CHECK(order.wake_tick == 15);
    OA_CHECK(order.pieces == 0x719u);

    wipe();
    ready_craft();
    ready_cargo();
    cargo_unit().node_list = 1;
    active->followed.kind = 14;
    active->followed.marks = 0x00080000u;
    active->followed.target = 0;
    active->followed.pos_x = 70;
    active->followed.pos_y = 71;
    active->followed.pos_z = 72;
    active->lift = 0;
    order = cargo_order();
    order.state = 2;
    state = 1;
    store = open_store();
    active->within = 0;
    OA_CHECK(sim_order_vtol_unload(craft(), order, 0, *game, state, store, active->hooks) == 2);
    OA_CHECK(named(0, "RepairUnit"));
    OA_CHECK(active->lift_subject == nullptr);

    wipe();
    ready_craft();
    ready_cargo();
    cargo_unit().node_list = 1;
    active->units[3] = {};
    active->units[3].slot_index = 4;
    active->units[3].seat = 2;
    active->units[3].flags = k_alive;
    active->followed.kind = 14;
    active->followed.marks = 0x00080000u;
    active->followed.target = 4;
    active->followed.pos_x = 70;
    active->followed.pos_y = 71;
    active->followed.pos_z = 72;
    active->lift = 1;
    order = cargo_order();
    order.state = 2;
    order.pieces = 5;
    state = 1;
    store = open_store();
    active->within = 0;
    OA_CHECK(sim_order_vtol_unload(craft(), order, 0, *game, state, store, active->hooks) == 3);
    OA_CHECK(named(0, "RepairUnit"));
    OA_CHECK(named(1, "VTOL_RepairUnit"));
    OA_CHECK(named(2, "BuildingBuild"));
    OA_CHECK(named(3, "MobileBuild"));
    OA_CHECK(named(4, "HelpBuild"));
    OA_CHECK(named(5, "VTOL_MobileBuild"));
    OA_CHECK(named(6, "VTOL_HelpBuild"));
    OA_CHECK(named(7, "VTOL_RepairUnit"));
    OA_CHECK(active->last_script == 15);
    OA_CHECK(active->last_subject == 4);
    OA_CHECK(
        active->draft_goal.x == 70 && active->draft_goal.y == 71 && active->draft_goal.z == 72
    );
    OA_CHECK(active->queue_head == 1);
    OA_CHECK(order.pieces == 0);

    wipe();
    ready_craft();
    ready_cargo();
    cargo_unit().node_list = 1;
    active->units[3] = {};
    active->units[3].slot_index = 4;
    active->units[3].seat = 2;
    active->followed.kind = 17;
    active->followed.marks = 0x00080000u;
    active->followed.target = 4;
    active->followed.pos_x = 80;
    active->build = 1;
    order = cargo_order();
    order.state = 2;
    order.pieces = 5;
    state = 1;
    store = open_store();
    active->within = 0;
    OA_CHECK(sim_order_vtol_unload(craft(), order, 0, *game, state, store, active->hooks) == 3);
    OA_CHECK(named(0, "RepairUnit"));
    OA_CHECK(named(1, "BuildingBuild"));
    OA_CHECK(named(2, "MobileBuild"));
    OA_CHECK(named(3, "HelpBuild"));
    OA_CHECK(active->asked_n == 5);
    OA_CHECK(named(4, "VTOL_HelpBuild"));
    OA_CHECK(active->last_script == 19);
    OA_CHECK(active->last_subject == 4);
    OA_CHECK(order.pieces == 0);

    wipe();
    ready_craft();
    ready_cargo();
    cargo_unit().node_list = 1;
    active->units[3] = {};
    active->units[3].slot_index = 4;
    active->units[3].seat = 2;
    active->followed.kind = 17;
    active->followed.marks = 0x00080000u;
    active->followed.target = 4;
    active->build = 1;
    active->vtol_help_id = 0;
    order = cargo_order();
    order.state = 2;
    state = 1;
    store = open_store();
    active->within = 0;
    OA_CHECK(sim_order_vtol_unload(craft(), order, 0, *game, state, store, active->hooks) == 2);
    OA_CHECK(active->order_count == 0);
    OA_CHECK(order.wake_tick == 15);

    wipe();
    ready_craft();
    ready_cargo();
    active->lift = 1;
    active->choose = 0;
    order = cargo_order();
    order.state = 2;
    state = 1;
    store = open_store();
    active->within = 0;
    OA_CHECK(sim_order_vtol_unload(craft(), order, 0, *game, state, store, active->hooks) == 2);
    OA_CHECK(active->choose_command == 8);
    OA_CHECK(active->choose_other == &cargo_unit());
    OA_CHECK(active->order_count == 0);
    OA_CHECK(order.wake_tick == 15);

    wipe();
    ready_craft();
    ready_cargo();
    active->lift = 1;
    active->choose = 21;
    order = cargo_order();
    order.state = 2;
    order.pieces = 9;
    state = 1;
    store = open_store();
    active->within = 0;
    OA_CHECK(sim_order_vtol_unload(craft(), order, 0, *game, state, store, active->hooks) == 3);
    OA_CHECK(active->last_script == 21);
    OA_CHECK(active->last_subject == 2);
    OA_CHECK(!active->saw_goal);
    OA_CHECK(order.pieces == 0);
    OA_CHECK(active->queue_head == 1);

    wipe();
    ready_craft();
    ready_cargo();
    active->lift = 1;
    active->choose = 21;
    active->zero_script = true;
    order = cargo_order();
    order.state = 2;
    state = 1;
    store = open_store();
    active->within = 0;
    OA_CHECK(sim_order_vtol_unload(craft(), order, 0, *game, state, store, active->hooks) == 8);
    OA_CHECK(active->destroy_n == 1);
    OA_CHECK(active->used[1] == 0);
    OA_CHECK(active->queue_head == 0);
    OA_CHECK(active->goal_count == 0);
}

void check_orbit() {
    wipe();
    ready_craft();
    ready_cargo();
    KingdomsOrder order = cargo_order();
    order.state = 2;
    order.count = 0;
    order.pieces = 1;
    uint32_t state = 8192;
    FlightStore store = open_store();
    active->within = 0;
    // 0x107 turns. The next value sets bit 0x8, which drops the cargo.
    OA_CHECK(
        sim_order_vtol_unload(craft(), order, 0x107u, *game, state, store, active->hooks) == 2
    );
    OA_CHECK(order.count == -0x4000);
    OA_CHECK(active->built_pos.x == 20971530);
    OA_CHECK(active->built_pos.y == 11);
    OA_CHECK(active->built_pos.z == 12);
    OA_CHECK(active->flags_at_attach == 1u);
    OA_CHECK(order.wake_tick == 15);
    OA_CHECK(order.pieces == 0x719u);
    OA_CHECK(active->mark_hold == 0x80);

    wipe();
    ready_craft();
    ready_cargo();
    craft().flags |= k_armed;
    craft().weapons[0].weapon = 1;
    craft().weapons[0].flags = static_cast<uint16_t>(k_attached);
    active->weapons[0].range = 1;
    active->selected = 0;
    order = cargo_order();
    order.state = 2;
    order.count = 0;
    state = 1;
    store = open_store();
    active->within = 0;
    OA_CHECK(sim_order_vtol_unload(craft(), order, 0, *game, state, store, active->hooks) == 2);
    OA_CHECK(active->built_pos.x == 10);
    OA_CHECK(active->built_pos.z == -10551284);
    OA_CHECK(order.wake_tick == 15);
    OA_CHECK(order.pieces == 0x719u);
}

void check_evade() {
    wipe();
    ready_craft();
    KingdomsOrder order{};
    uint32_t state = 1;
    FlightStore store = open_store();
    OA_CHECK(sim_order_vtol_evade(craft(), order, 0x200u, *game, state, store, active->hooks) == 7);

    wipe();
    ready_craft();
    craft().flags |= k_armed;
    order = {};
    state = 1;
    store = open_store();
    OA_CHECK(sim_order_vtol_evade(craft(), order, 0x200u, *game, state, store, active->hooks) == 5);

    wipe();
    ready_craft();
    craft().flags |= k_armed;
    order = {};
    order.state = 1;
    set_stage(craft(), 5);
    state = 15;
    store = open_store();
    OA_CHECK(sim_order_vtol_evade(craft(), order, 0, *game, state, store, active->hooks) == 0);
    OA_CHECK(active->last_heading == 32);
    OA_CHECK(order.wake_tick == 1);

    wipe();
    ready_craft();
    craft().flags |= k_armed;
    order = {};
    order.extra = 50;
    order.limit = 9;
    state = 1;
    store = open_store();
    active->within = 1;
    OA_CHECK(sim_order_vtol_evade(craft(), order, 0, *game, state, store, active->hooks) == 0);
    OA_CHECK(active->within_mode == 5);
    OA_CHECK(active->last_tag == 0);
    OA_CHECK(active->last_span == -4);

    wipe();
    ready_craft();
    craft().flags |= k_armed;
    order = {};
    order.extra = 100;
    order.limit = 0;
    state = 1;
    store = open_store();
    active->within = 1;
    OA_CHECK(sim_order_vtol_evade(craft(), order, 0, *game, state, store, active->hooks) == 0);
    OA_CHECK(active->last_tag == -1);
    OA_CHECK(active->last_span == -4);

    wipe();
    ready_craft();
    craft().flags |= k_armed;
    order = {};
    order.extra = 100;
    order.limit = 5;
    state = 1;
    store = open_store();
    active->within = 1;
    OA_CHECK(sim_order_vtol_evade(craft(), order, 0, *game, state, store, active->hooks) == 0);
    OA_CHECK(active->last_tag == 1);

    wipe();
    ready_craft();
    craft().flags |= k_armed;
    order = {};
    order.extra = -1;
    state = 1;
    store = open_store();
    active->within = 1;
    OA_CHECK(sim_order_vtol_evade(craft(), order, 0, *game, state, store, active->hooks) == 0);
    OA_CHECK(active->last_tag == 0);

    wipe();
    ready_craft();
    craft().flags |= k_armed;
    order = {};
    order.marks = 0x08000000u;
    state = 2;
    store = open_store();
    active->within = 1;
    OA_CHECK(sim_order_vtol_evade(craft(), order, 0, *game, state, store, active->hooks) == 8);
    OA_CHECK(active->leave_n == 1);
    OA_CHECK(active->clear_which == -1);

    wipe();
    ready_craft();
    craft().flags |= k_armed;
    order = {};
    order.marks = 0x08000000u;
    order.next = 2;
    active->next_order.marks = 0x01000000u;
    state = 2;
    store = open_store();
    active->within = 1;
    OA_CHECK(sim_order_vtol_evade(craft(), order, 0, *game, state, store, active->hooks) == 8);
    OA_CHECK(active->leave_n == 0);

    wipe();
    ready_craft();
    craft().flags |= k_armed;
    order = {};
    order.marks = 0x08000000u;
    order.next = 2;
    active->next_order.marks = 0x01000000u | 0x04000000u;
    state = 2;
    store = open_store();
    active->within = 1;
    OA_CHECK(sim_order_vtol_evade(craft(), order, 0, *game, state, store, active->hooks) == 8);
    OA_CHECK(active->leave_n == 1);

    wipe();
    ready_craft();
    craft().flags |= k_armed;
    order = {};
    order.marks = 0x08000000u;
    state = 1;
    store = open_store();
    active->within = 1;
    OA_CHECK(sim_order_vtol_evade(craft(), order, 0, *game, state, store, active->hooks) == 0);
    OA_CHECK(active->leave_n == 0);
    OA_CHECK(active->last_span == -4);

    wipe();
    ready_craft();
    craft().flags |= k_armed;
    active->units[3] = {};
    active->units[3].slot_index = 4;
    active->units[3].seat = 2;
    order = {};
    order.target = 4;
    order.pieces = 6;
    state = 1;
    store = open_store();
    active->within = 0;
    active->queue_result = 1;
    OA_CHECK(sim_order_vtol_evade(craft(), order, 0, *game, state, store, active->hooks) == 0);
    OA_CHECK(order.pieces == 0);
    OA_CHECK(active->begin_n == 0);
    OA_CHECK(active->queue_a == 0 && active->queue_c == 0);

    wipe();
    ready_craft();
    craft().flags |= k_armed;
    active->units[3].slot_index = 4;
    active->units[3].seat = 2;
    order = {};
    order.target = 4;
    state = 1;
    store = open_store();
    active->within = 0;
    active->queue_result = 0;
    OA_CHECK(sim_order_vtol_evade(craft(), order, 0, *game, state, store, active->hooks) == 1);
    OA_CHECK(active->begin_n == 0);

    wipe();
    ready_craft();
    craft().flags |= k_armed;
    order = {};
    order.count = 99;
    state = 1;
    store = open_store();
    active->within = 0;
    OA_CHECK(sim_order_vtol_evade(craft(), order, 0, *game, state, store, active->hooks) == 1);
    OA_CHECK(order.pos_x == 1000 && order.pos_y == 20 && order.pos_z == 2000);
    OA_CHECK(active->heading_at_begin == 16807);
    OA_CHECK(order.extra == 1);
    OA_CHECK(active->begin_n == 1);

    wipe();
    ready_craft();
    craft().flags |= k_armed;
    order = {};
    order.pos_x = 1;
    state = 1;
    store = open_store();
    active->within = 0;
    OA_CHECK(sim_order_vtol_evade(craft(), order, 0, *game, state, store, active->hooks) == 1);
    OA_CHECK(order.pos_x == 1);
    OA_CHECK(order.pos_y == 0);

    wipe();
    ready_craft();
    craft().flags |= k_armed;
    order = {};
    order.state = 1;
    order.pieces = 0x11;
    state = 1;
    store = open_store();
    active->within = 0;
    active->picked = &active->units[3];
    active->units[3].slot_index = 4;
    active->units[3].seat = 2;
    active->queue_result = 1;
    OA_CHECK(sim_order_vtol_evade(craft(), order, 0, *game, state, store, active->hooks) == 5);
    OA_CHECK(active->notify_code == 3);
    OA_CHECK(active->queue_c == 1);
    OA_CHECK(order.pieces == 0x11u);
    OA_CHECK(active->goal_builds == 0);

    wipe();
    ready_craft();
    craft().flags |= k_armed;
    craft().weapons[0].weapon = 1;
    active->weapons[0].range = 1;
    active->selected = 0x100;
    order = {};
    order.state = 1;
    order.pos_x = 10;
    order.pos_y = 11;
    order.pos_z = 12;
    order.count = 0;
    state = 1;
    store = open_store();
    active->within = 0;
    // 0x1ff turns. The next value is the cancel bit.
    OA_CHECK(sim_order_vtol_evade(craft(), order, 0x1ffu, *game, state, store, active->hooks) == 2);
    OA_CHECK(order.count == -0x5555 - 423);
    OA_CHECK(order.wake_tick == 49);
    OA_CHECK(order.pieces == 0x701u);
    OA_CHECK(active->built_pos.x == 8914258 && active->built_pos.z == 5645316);
    OA_CHECK(active->built_pos.y == 11);
    OA_CHECK(active->selected == 0x100u);

    wipe();
    ready_craft();
    craft().flags |= k_armed;
    order = {};
    order.state = 4;
    state = 1;
    store = open_store();
    active->within = 0;
    OA_CHECK(sim_order_vtol_evade(craft(), order, 0, *game, state, store, active->hooks) == 7);

    wipe();
    ready_craft();
    craft().flags |= k_armed;
    order = {};
    order.state = 1;
    order.marks = 0x08000000u;
    craft().weapons[0].weapon = 1;
    active->selected = 0;
    state = 25;
    store = open_store();
    active->within = 0;
    OA_CHECK(sim_order_vtol_evade(craft(), order, 0, *game, state, store, active->hooks) == 2);
    OA_CHECK(order.marks == 0);
}

void check_seek() {
    wipe();
    ready_craft();
    set_altitude(craft(), 50);
    KingdomsOrder order{};
    uint32_t state = 1;
    FlightStore store = open_store();
    OA_CHECK(
        sim_order_vtol_seek_attack(craft(), order, 0x200u, *game, state, store, active->hooks) == 5
    );
    OA_CHECK(active->goal_builds == 0);

    wipe();
    ready_craft();
    order = {};
    set_stage(craft(), 5);
    state = 15;
    store = open_store();
    OA_CHECK(
        sim_order_vtol_seek_attack(craft(), order, 0, *game, state, store, active->hooks) == 0
    );
    OA_CHECK(active->last_heading == 32);
    OA_CHECK(order.wake_tick == 1);
    OA_CHECK(active->begin_n == 0);

    wipe();
    ready_craft();
    order = {};
    order.marks = 0x08000000u;
    state = 4;
    store = open_store();
    active->within = 1;
    OA_CHECK(
        sim_order_vtol_seek_attack(craft(), order, 0, *game, state, store, active->hooks) == 2
    );
    OA_CHECK(active->within_mode == 4);
    OA_CHECK(active->leave_n == 1);
    OA_CHECK(active->clear_which == 0);

    wipe();
    ready_craft();
    order = {};
    state = 1;
    store = open_store();
    active->within = 1;
    OA_CHECK(
        sim_order_vtol_seek_attack(craft(), order, 0, *game, state, store, active->hooks) == 0
    );
    OA_CHECK(active->last_span == -3);
    OA_CHECK(active->last_tag == 0);

    wipe();
    ready_craft();
    order = {};
    state = 1;
    store = open_store();
    active->within = 0;
    OA_CHECK(
        sim_order_vtol_seek_attack(craft(), order, 0, *game, state, store, active->hooks) == 1
    );
    OA_CHECK(order.pos_x == 1000 && order.pos_y == 20 && order.pos_z == 2000);
    OA_CHECK(order.count == 16807);
    OA_CHECK(order.extra == 1);
    OA_CHECK(active->begin_n == 0);

    wipe();
    ready_craft();
    order = {};
    order.pos_y = 5;
    state = 1;
    store = open_store();
    active->within = 0;
    OA_CHECK(
        sim_order_vtol_seek_attack(craft(), order, 0, *game, state, store, active->hooks) == 1
    );
    OA_CHECK(order.pos_y == 5);
    OA_CHECK(order.pos_x == 0);

    wipe();
    ready_craft();
    order = {};
    order.state = 1;
    order.pos_x = 10;
    order.pos_y = 11;
    order.pos_z = 12;
    order.count = 0;
    state = 1;
    store = open_store();
    active->within = 0;
    OA_CHECK(
        sim_order_vtol_seek_attack(craft(), order, 0, *game, state, store, active->hooks) == 2
    );
    OA_CHECK(active->visit_radius == 131072);
    OA_CHECK(active->visit_pos.x == 1000 && active->visit_pos.z == 2000);
    OA_CHECK(active->built_pos.x == 10 && active->built_pos.z == -10485748);
    OA_CHECK(active->built_pos.y == 11);
    OA_CHECK(order.wake_tick == 7);
    OA_CHECK(order.pieces == 0x719u);
    OA_CHECK(store.visit_count == 0);

    wipe();
    ready_craft();
    active->def.sight_distance = -2;
    order = {};
    order.state = 1;
    order.count = 0;
    state = 8192;
    store = open_store();
    active->within = 0;
    // 0x1ff turns. The next value is the cancel bit.
    OA_CHECK(
        sim_order_vtol_seek_attack(craft(), order, 0x1ffu, *game, state, store, active->hooks) == 2
    );
    OA_CHECK(active->visit_radius == -131072);
    OA_CHECK(order.count == -0x4000);
    OA_CHECK(order.wake_tick == 8);

    wipe();
    ready_craft();
    craft().flags |= k_armed;
    craft().weapons[0].weapon = 1;
    active->weapons[0].range = 1;
    active->selected = 0;
    order = {};
    order.state = 1;
    order.pos_x = 10;
    order.pos_y = 11;
    order.pos_z = 12;
    state = 1;
    store = open_store();
    active->within = 0;
    OA_CHECK(
        sim_order_vtol_seek_attack(craft(), order, 0, *game, state, store, active->hooks) == 2
    );
    OA_CHECK(active->built_pos.x == 10);

    wipe();
    ready_craft();
    active->units[5] = {};
    active->units[5].slot_index = 6;
    active->units[5].flags = k_alive;
    active->units[5].seat = 2;
    active->players[1].allied[1] = 1;
    active->plant_visit = true;
    active->choose = 21;
    order = {};
    order.state = 1;
    order.pieces = 4;
    state = 1;
    store = open_store();
    active->within = 0;
    OA_CHECK(
        sim_order_vtol_seek_attack(craft(), order, 0, *game, state, store, active->hooks) == 3
    );
    OA_CHECK(active->choose_command == 7);
    OA_CHECK(active->choose_other == &active->units[5]);
    OA_CHECK(active->last_subject == 6);
    OA_CHECK(active->last_script == 21);
    OA_CHECK(!active->saw_goal);
    OA_CHECK(order.pieces == 0);
    OA_CHECK(active->queue_head == 1);
    OA_CHECK(store.visit_count == 0);
    OA_CHECK(active->attach_null);

    wipe();
    ready_craft();
    active->units[5].slot_index = 6;
    active->units[5].flags = k_alive;
    active->units[5].seat = 2;
    active->players[1].allied[1] = 1;
    active->plant_visit = true;
    active->choose = 0;
    order = {};
    order.state = 1;
    state = 1;
    store = open_store();
    active->within = 0;
    OA_CHECK(
        sim_order_vtol_seek_attack(craft(), order, 0, *game, state, store, active->hooks) == 8
    );
    OA_CHECK(active->constructs == 0);
    OA_CHECK(store.visit_count == 0);

    wipe();
    ready_craft();
    active->units[5].slot_index = 6;
    active->units[5].flags = k_alive;
    active->units[5].seat = 2;
    active->players[1].allied[1] = 1;
    active->plant_visit = true;
    active->choose = 21;
    active->zero_script = true;
    order = {};
    order.state = 1;
    state = 1;
    store = open_store();
    active->within = 0;
    OA_CHECK(
        sim_order_vtol_seek_attack(craft(), order, 0, *game, state, store, active->hooks) == 8
    );
    OA_CHECK(active->destroy_n == 1);
    OA_CHECK(active->used[1] == 0);
    OA_CHECK(store.visit_count == 0);

    wipe();
    ready_craft();
    order = {};
    order.state = 3;
    state = 1;
    store = open_store();
    active->within = 0;
    OA_CHECK(
        sim_order_vtol_seek_attack(craft(), order, 0, *game, state, store, active->hooks) == 7
    );
}

template <typename Fn>
void expect_abort(Fn&& call) {
#ifndef _WIN32
    const pid_t child = fork();
    if (child == 0) {
        std::signal(SIGABRT, [](int) { _exit(99); });
        call();
        _exit(0);
    }
    int status = 0;
    OA_CHECK(waitpid(child, &status, 0) == child);
    OA_CHECK(WIFEXITED(status) && WEXITSTATUS(status) == 99);
#else
    (void)call;
    // This check needs a child process.
#endif
}

void check_stops() {
    wipe();
    ready_craft();
    ready_cargo();
    KingdomsOrder order = cargo_order();
    order.state = 1;
    set_stage(craft(), 5);
    uint32_t state = 15;
    FlightStore store = open_store();
    store.reserve_order = nullptr;
    expect_abort([&] {
        sim_order_vtol_unload(craft(), order, 0, *game, state, store, active->hooks);
    });
    store.reserve_order = [](orders::OrderQueueEnv&) -> KingdomsOrder* { return nullptr; };
    expect_abort([&] {
        sim_order_vtol_unload(craft(), order, 0, *game, state, store, active->hooks);
    });

    wipe();
    ready_craft();
    ready_cargo();
    set_altitude(craft(), 50);
    order = cargo_order();
    state = 1;
    store = open_store();
    store.reserve_goal = nullptr;
    expect_abort([&] {
        sim_order_vtol_unload(craft(), order, 0, *game, state, store, active->hooks);
    });
    store.reserve_goal = [](orders::OrderQueueEnv&) -> FlightGoal* { return nullptr; };
    expect_abort([&] {
        sim_order_vtol_unload(craft(), order, 0, *game, state, store, active->hooks);
    });

    wipe();
    ready_craft();
    ready_cargo();
    order = cargo_order();
    order.state = 1;
    set_stage(craft(), 5);
    state = 15;
    store = open_store();
    active->hooks.script_id_of = nullptr;
    expect_abort([&] {
        sim_order_vtol_unload(craft(), order, 0, *game, state, store, active->hooks);
    });
    active->hooks.script_id_of = on_script;

    wipe();
    ready_craft();
    ready_cargo();
    cargo_unit().credit_unit = k_attacker_credit;
    active->units[2] = {};
    active->units[2].flags = k_alive;
    active->units[2].slot_index = 3;
    active->units[2].seat = 2;
    active->players[0].index = 11;
    order = cargo_order();
    order.state = 2;
    state = 1;
    store = open_store();
    active->within = 0;
    expect_abort([&] {
        sim_order_vtol_unload(craft(), order, 0x10u, *game, state, store, active->hooks);
    });

    wipe();
    ready_craft();
    ready_cargo();
    craft().flags |= k_armed;
    order = cargo_order();
    order.state = 2;
    state = 1;
    store = open_store();
    active->within = 0;
    active->selected = 3;
    expect_abort([&] {
        sim_order_vtol_unload(craft(), order, 0, *game, state, store, active->hooks);
    });
    wipe();
    ready_craft();
    ready_cargo();
    arm_three();
    craft().flags |= k_fire;
    cargo_unit().credit_unit = k_attacker_credit;
    active->units[2].slot_index = 3;
    active->units[2].flags = k_alive;
    active->units[2].seat = 2;
    order = cargo_order();
    order.state = 2;
    store = open_store();
    expect_abort([&] {
        active->hooks.store_target = nullptr;
        sim_order_vtol_unload(craft(), order, 16, *game, state, store, active->hooks);
    });
    active->players[1].allied[1] = 1;
    GroundSearch search{craft(), store, active->hooks};
    store.visit_capacity = 1;
    sim_push_ground_unit(search, cargo_unit());
    OA_CHECK(store.visit_count == 1 && store.visited[0] == &cargo_unit());
    expect_abort([&] { sim_push_ground_unit(search, active->units[2]); });
    store.visit_count = 0;
    active->players[0].index = 11;
    expect_abort([&] { sim_push_ground_unit(search, cargo_unit()); });
    active->players[0].index = 10;
    active->players[1].allied[10] = 1;
    sim_push_ground_unit(search, cargo_unit());
    OA_CHECK(store.visit_count == 1);
}

void check_visitor() {
    for (const auto& row : ground_cases) {
        wipe();
        ready_craft();
        ready_cargo();
        auto& candidate = cargo_unit();
        candidate.flags = row.candidate_flags;
        active->players[0].index = row.seat_index;
        active->players[1].allied[2] = row.other_ally;
        active->ground_def.trait_flags = row.kind_traits;
        auto store = open_store();
        const bool self = row.visitor_excluded.buffer == ground_candidate;
        if (self) {
            active->players[1].index = row.seat_index;
        }
        GroundSearch search{self ? candidate : craft(), store, active->hooks};
        sim_push_ground_unit(search, candidate);
        // A first append grows the list by one four-byte slot. The bounded
        // store holds the same unit without allocating or releasing memory.
        uint32_t list[4]{};
        uint32_t slot = 0;
        for (unsigned i = 0; i < row.change_count; ++i) {
            const auto& change = ground_changes[row.first_change + i];
            uint32_t& word = change.buffer == ground_list ? list[change.offset / 4] : slot;
            word |= static_cast<uint32_t>(change.value) << ((change.offset % 4) * 8);
        }
        OA_CHECK(store.visit_count == (list[2] - list[1]) / 4);
        OA_CHECK(list[3] == list[2]);
        if (row.call_count == 0) {
            OA_CHECK(slot == 0 && store.visited[0] == nullptr);
            continue;
        }
        OA_CHECK(row.call_count == 2);
        const auto& alloc = ground_calls[row.first_call];
        const auto& release = ground_calls[row.first_call + 1];
        OA_CHECK(alloc.called == ground_calls_allocate && alloc.arguments[0].offset == 4);
        OA_CHECK(alloc.result.buffer == ground_slots);
        OA_CHECK(release.called == ground_calls_release && release.arguments[0].offset == 0);
        OA_CHECK(slot == 0x38001500u && store.visited[0] == &candidate);
        active->units[2] = candidate;
        sim_push_ground_unit(search, active->units[2]);
        OA_CHECK(
            store.visit_count == 2 && store.visited[0] == &candidate &&
            store.visited[1] == &active->units[2]
        );
    }
}

// All three sets use the same buffer and call numbers. Compare pointers
// by record and field. A script lookup makes five comparisons in a table
// of 31 names, then checks the selected name for equality.
template <class Case, class Call>
void check_calls(
    const Case& row, const Call* calls, const FlightStore& store, KingdomsOrder& expected
) {
    unsigned seen = 0;
    for (unsigned i = 0; i < row.call_count; ++i) {
        const auto& call = calls[row.first_call + i];
        const auto which = static_cast<UnloadCalled>(call.called);
        if (which == unload_calls_alloc) {
            OA_CHECK(call.argument_count == 1 && call.result.buffer == unload_storage);
            OA_CHECK(
                call.arguments[0].offset == 114
                    ? active->order_count == 1
                    : call.arguments[0].offset == 54 && active->goal_count == 1
            );
            continue;
        }
        if (which == unload_calls_vecfree || which == unload_calls_free) {
            OA_CHECK(store.visit_count == 0);
            if (which == unload_calls_vecfree) {
                OA_CHECK(
                    call.arguments[1].buffer == unload_visits && call.arguments[2].offset == 4
                );
                OA_CHECK(store.visited[0] == active->visitor_unit);
            } else {
                OA_CHECK(call.arguments[0].buffer == (active->plant_visit ? unload_visits : -1));
            }
            continue;
        }
        if (which == unload_calls_wait) {
            OA_CHECK(call.arguments[0].buffer == unload_order && call.argument_count == 2);
            expected.pieces |= 1;
            expected.wake_tick = static_cast<uint32_t>(call.arguments[1].offset);
            OA_CHECK(seen == active->calls);
            continue;
        }
        OA_CHECK(seen < active->calls);
        if (seen >= active->calls)
            break;
        const auto& event = active->log[seen++];
        OA_CHECK(event.called == which);
        if (which == unload_calls_compare) {
            OA_CHECK(i + 5 < row.call_count);
            if (i + 5 >= row.call_count)
                break;
            for (unsigned j = 0; j < 6; ++j) {
                const auto& probe = calls[row.first_call + i + j];
                OA_CHECK(static_cast<UnloadCalled>(probe.called) == unload_calls_compare);
                OA_CHECK(probe.argument_count == 2 && probe.arguments[1].buffer == -3);
            }
            i += 5;
            const auto& hit = calls[row.first_call + i];
            OA_CHECK(
                event.arguments[0].offset ==
                (hit.result.offset == 0 ? hit.arguments[0].offset - 1 : 0)
            );
            continue;
        }
        OA_CHECK(event.argument_count == call.argument_count);
        for (unsigned j = 0; j < call.argument_count; ++j) {
            const auto& arg = call.arguments[j];
            const auto& actual = event.arguments[j];
            if (which == unload_calls_ctor && j == 1) {
                // Only the script byte is consumed. The guard carries a
                // stack word whose low byte is the seek-guard script.
                OA_CHECK(actual.offset == (arg.buffer == -2 ? 13 : (arg.offset & 255)));
            } else {
                OA_CHECK(actual.buffer == arg.buffer && actual.offset == arg.offset);
            }
        }
    }
    OA_CHECK(seen == active->calls);
}

template <class Case, class Change, class Call, class Routine>
void replay(const Case& row, const Change* changes, const Call* calls, Routine routine) {
    wipe();
    ready_craft();
    ready_cargo();
    const std::string_view name(row.name);
    auto& w = *active;
    auto& unit = craft();
    auto& cargo = cargo_unit();
    unit.flags = row.craft_flags;
    unit.stage = row.craft_stage;
    set_altitude(unit, row.craft_altitude);
    unit.pos_x = row.craft_position[0];
    unit.pos_y = row.craft_position[1];
    unit.pos_z = row.craft_position[2];
    for (auto& slot : unit.weapons) {
        slot.weapon = 1;
        slot.flags = 4;
    }
    cargo.flags = row.cargo_flags;
    cargo.credit_unit = row.cargo_credit.buffer == unload_credit ? k_attacker_credit : 0;
    cargo.node_list = row.cargo_node.buffer == unload_follow ? 1 : 0;
    w.units[2].slot_index = 3;
    w.units[2].seat = 2;
    w.units[2].flags = row.credit_flags;
    w.units[3].slot_index = 4;
    w.units[3].seat = 2;
    w.units[3].flags = row.other_flags;
    w.followed.kind = row.follow_kind;
    w.followed.target = 4;
    w.followed.marks = name == "not ready" ? 0 : 0x80000;
    w.followed.pos_x = 70;
    w.followed.pos_y = 71;
    w.followed.pos_z = 72;
    w.next_order.marks = row.next_marks;
    w.def.sight_distance = -2;
    w.def.bad_target_primary = w.def.bad_target_secondary = w.def.bad_target_special =
        w.def.no_target = 1;
    w.targets[0] = &w.units[4];
    w.targets[1] = &w.units[3];
    w.targets[2] = &w.units[2];
    w.damages[2] = 1;
    w.build_follow_only = true;
    w.build = name == "builder" || name == "absent help";
    if (name == "absent help")
        w.vtol_help_id = 0;
    if (name == "repair") {
        w.lift_n = 2;
        w.lift_answers[1] = 1;
    }
    w.within = name.starts_with("lateral") || name == "keep squad" || name == "leave squad" ||
               name == "formation" || name == "drop squad";
    w.lift = name == "follow";
    w.choose = (name == "found" || name == "follow") ? 21 : 0;
    w.plant_visit = name == "found" || name == "no script";
    if (w.plant_visit) {
        w.visitor_unit = &w.units[3];
        w.players[1].allied[1] = 1;
    }
    KingdomsOrder order{};
    order.state = row.order_state;
    order.target = row.order_target.buffer == unload_cargo ? 2 : 0;
    order.pieces = row.order_pieces;
    order.marks = row.order_marks;
    order.extra = row.order_extra;
    order.limit = row.order_limit;
    order.next = row.order_next.buffer == unload_next ? 2 : 0;
    order.pos_x = row.order_goal[0];
    order.pos_y = row.order_goal[1];
    order.pos_z = row.order_goal[2];
    KingdomsOrder expected = order;
    KingdomsOrder created{};
    for (unsigned i = 0; i < row.change_count; ++i) {
        const auto& change = changes[row.first_change + i];
        OA_CHECK(change.buffer == unload_order || change.buffer == unload_storage);
        auto& record = change.buffer == unload_order ? expected : created;
        reinterpret_cast<unsigned char*>(&record)[change.offset] = change.value;
    }
    auto store = open_store();
    uint32_t state = row.seed;
    w.state = &state;
    KingdomsUnit before[8]{};
    std::memcpy(before, w.units, sizeof before);
    const auto result = routine(unit, order, row.reason, *game, state, store, w.hooks);
    OA_CHECK(result == row.result);
    OA_CHECK(state == (row.seed_written ? row.seed_after : row.seed));
    check_calls(row, calls, store, expected);
    OA_CHECK(std::memcmp(&expected, &order, sizeof order) == 0);
    OA_CHECK(std::memcmp(&created, &w.orders[1], sizeof created) == 0);
    OA_CHECK(std::memcmp(before, w.units, sizeof w.units) == 0);
    if (name == "credit") {
        OA_CHECK(w.target_n == 3 && w.damage_n == 2 && w.store_n == 2);
        OA_CHECK(w.store_slots[0] == 0 && w.store_slots[1] == 1);
    }
    if (name == "hold fire")
        OA_CHECK(w.target_n == 0 && w.damage_n == 0 && w.store_n == 0);
    if (name == "absent help")
        OA_CHECK(w.attach_n == 2 && w.first_detach && !w.attach_null);
    if (name == "builder" || name == "repair") {
        OA_CHECK(w.attach_n == 1 && w.first_detach);
        OA_CHECK(w.draft_goal.x == 70 && w.draft_goal.y == 71 && w.draft_goal.z == 72);
    }
    if (name == "step")
        OA_CHECK(w.at_lookup == 16807);
    if ((w.plant_visit || w.goal_builds > 0) && routine == sim_order_vtol_seek_attack) {
        OA_CHECK(w.visit_radius == -131072);
        OA_CHECK(w.visit_pos.x == 1000 && w.visit_pos.y == 20 && w.visit_pos.z == 2000);
    }
    if (w.goal_builds == 0)
        return;
    if (name == "evading")
        OA_CHECK(w.at_attach == 16807);
    if (routine == sim_order_vtol_seek_attack)
        OA_CHECK(w.at_attach == (name == "turn" ? 137682944u : 1u));
    FlightPos point{10, 11, -20971508};
    if (name == "near edge")
        point = {49658111, 40, 17450753};
    else if (name == "ceiling")
        point = {49592576, 40, 17516288};
    else if (name == "evading")
        point = {8914258, 11, 5645316};
    else if (name == "armed")
        point = {10, 11, -10551284};
    else if (name == "turn")
        point = {10485760, 0, 0};
    else if (name == "unarmed")
        point = routine == sim_order_vtol_unload ? FlightPos{20971530, 11, 12}
                                                 : FlightPos{10, 11, -10485748};
    OA_CHECK(w.built_pos.x == point.x && w.built_pos.y == point.y && w.built_pos.z == point.z);
}

void check_recordings() {
    check_visitor();
    game->screen_div_x = 1024;
    game->screen_div_y = 1024;
    for (const auto& row : unload_cases)
        replay(row, unload_changes, unload_calls, sim_order_vtol_unload);
    for (const auto& row : evade_cases)
        replay(row, evade_changes, evade_calls, sim_order_vtol_evade);
    for (const auto& row : seek_cases)
        replay(row, seek_changes, seek_calls, sim_order_vtol_seek_attack);
}

} // namespace

int main() {
    using oa::kingdoms::sim::orders::vtol_flight_not_implemented;
    static KingdomsGame match{};
    static World world{};
    game = &match;
    active = &world;
    game->altitude_limit = 50;
    game->screen_div_x = 1;
    game->screen_div_y = 2;
    bind(world);
    std::printf("not implemented %zu\n", vtol_flight_not_implemented.size());
    for (const std::string_view name : vtol_flight_not_implemented) {
        std::fwrite(name.data(), 1, name.size(), stdout);
        std::fputc('\n', stdout);
    }
    OA_CHECK(vtol_flight_not_implemented.size() == 0);
    check_recordings();
    check_guard();

    check_step_and_span();
    check_phases();
    check_weapons();
    check_follow();
    check_orbit();
    check_evade();
    check_seek();
    check_stops();
    return oa::test::check_exit_status();
}
