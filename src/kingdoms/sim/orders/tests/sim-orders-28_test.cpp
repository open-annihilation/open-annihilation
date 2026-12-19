// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Selection and gesture decisions, callback binding, area repairs and damage lookups.
#include "oa/kingdoms/sim/core/walk.hpp"
#include "oa/kingdoms/sim/orders/command_dispatch.hpp"
#include "oa/kingdoms/sim/orders/seat_grids.hpp"
#include "../src/seat_selection.hpp"
#include "oa/test/check.hpp"

#include <array>
#include <bit>
#include <cstdint>
#include <cstring>
#include <span>
#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {

using namespace oa::kingdoms;
using namespace oa::kingdoms::sim::orders;

// clang-format off
// Reference cases, generated: set rzhjvpsxjz, 5 cases. Do not edit by hand.
enum RebindBuffer : int8_t { rebind_node, rebind_unit };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RebindRef {
    int8_t buffer{};
    int64_t offset{};
};
struct RebindCase {
    const char* name{};
    RebindRef node_ref{};
    RebindRef target{};
    uint32_t unit_flags{};
    /// Index into rebind_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr RebindCase rebind_cases[] = {
    {"null", {rebind_node, 0}, {-1, 0}, 0u, 0, 2},
    {"live", {rebind_node, 0}, {rebind_unit, 0}, 16777216u, 2, 2},
    {"held", {rebind_node, 0}, {rebind_unit, 0}, 16781312u, 4, 2},
    {"dead", {rebind_node, 0}, {rebind_unit, 0}, 1u, 6, 2},
    {"other flags", {rebind_node, 0}, {rebind_unit, 0}, 16777217u, 8, 2},
};
enum RebindCalled : uint8_t { rebind_calls_detach, rebind_calls_attach };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct RebindCall {
    RebindCalled called{};
    uint8_t argument_count{};
    RebindRef arguments[2]{};
    RebindRef result{};
};
inline constexpr RebindCall rebind_calls[] = {
    {rebind_calls_detach, 1, {{rebind_node, 0}}, {-1, 0}},
    {rebind_calls_attach, 2, {{rebind_node, 0}, {-1, 0}}, {-1, 0}},
    {rebind_calls_detach, 1, {{rebind_node, 0}}, {-1, 0}},
    {rebind_calls_attach, 2, {{rebind_node, 0}, {rebind_unit, 0}}, {-1, 0}},
    {rebind_calls_detach, 1, {{rebind_node, 0}}, {-1, 0}},
    {rebind_calls_attach, 2, {{rebind_node, 0}, {-1, 0}}, {-1, 0}},
    {rebind_calls_detach, 1, {{rebind_node, 0}}, {-1, 0}},
    {rebind_calls_attach, 2, {{rebind_node, 0}, {-1, 0}}, {-1, 0}},
    {rebind_calls_detach, 1, {{rebind_node, 0}}, {-1, 0}},
    {rebind_calls_attach, 2, {{rebind_node, 0}, {rebind_unit, 0}}, {-1, 0}},
};
// End of reference cases rzhjvpsxjz.
// Reference cases, generated: set jtwygwwghw, 8 cases. Do not edit by hand.
enum PairBuffer : int8_t { pair_actor, pair_target, pair_first, pair_second };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PairRef {
    int8_t buffer{};
    int64_t offset{};
};
struct PairCase {
    const char* name{};
    PairRef actor_ref{};
    PairRef target_ref{};
    PairRef actor_def{};
    PairRef target_def{};
    uint32_t target_flags{};
    uint32_t first_bits{};
    uint32_t second_bits{};
    int32_t result{};
};
inline constexpr PairCase pair_cases[] = {
    {"can", {pair_actor, 0}, {pair_target, 0}, {pair_first, 0}, {pair_second, 0}, 0u, 2048u, 0u, 1},
    {"cannot", {pair_actor, 0}, {pair_target, 0}, {pair_first, 0}, {pair_second, 0}, 0u, 1u, 0u, 0},
    {"state one", {pair_actor, 0}, {pair_target, 0}, {pair_first, 0}, {pair_second, 0}, 1u, 2048u, 1u, 1},
    {"state two", {pair_actor, 0}, {pair_target, 0}, {pair_first, 0}, {pair_second, 0}, 6u, 2048u, 0u, 0},
    {"state three", {pair_actor, 0}, {pair_target, 0}, {pair_first, 0}, {pair_second, 0}, 3u, 2048u, 0u, 1},
    {"capture", {pair_actor, 0}, {pair_target, 0}, {pair_first, 0}, {pair_second, 0}, 0u, 2048u, 8192u, 0},
    {"other", {pair_actor, 0}, {pair_target, 0}, {pair_first, 0}, {pair_second, 0}, 0u, 4096u, 0u, 0},
    {"both", {pair_actor, 0}, {pair_target, 0}, {pair_first, 0}, {pair_second, 0}, 0u, 2048u, 8191u, 1},
};
// End of reference cases jtwygwwghw.
// Reference cases, generated: set yvmvpmrgqv, 22 cases. Do not edit by hand.
enum VisitBuffer : int8_t { visit_visit, visit_rules, visit_actor, visit_target, visit_owner, visit_other };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct VisitRef {
    int8_t buffer{};
    int64_t offset{};
};
struct VisitCase {
    const char* name{};
    VisitRef state{};
    VisitRef candidate{};
    VisitRef visit_actor{};
    VisitRef visit_rules{};
    uint32_t visit_apply{};
    uint32_t visit_count{};
    /// Bit pattern.
    uint32_t rules_scale{};
    int32_t rules_radius{};
    /// Bit pattern.
    uint32_t rules_base{};
    uint8_t rules_enemy{};
    uint8_t rules_factor{};
    uint16_t actor_kind{};
    int32_t actor_x{};
    int32_t actor_z{};
    uint32_t actor_flags{};
    VisitRef actor_seat{};
    uint16_t target_kind{};
    int32_t target_x{};
    int32_t target_z{};
    uint32_t target_flags{};
    VisitRef target_seat{};
    /// Bit pattern.
    uint32_t target_build{};
    uint8_t owner_allied{};
    uint8_t other_index{};
    /// Index into visit_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into visit_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr VisitCase visit_cases[] = {
    {"count", {visit_visit, 0}, {visit_target, 0}, {visit_actor, 0}, {visit_rules, 0}, 0u, 3u, 0x40600000u, 8, 0x3e800000u, 0u, 0u, 3u, 196608, -262144, 1u, {visit_owner, 0}, 4u, 0, 0, 16777216u, {visit_other, 0}, 0x00000000u, 1u, 3u, 0, 1, 0, 0},
    {"wrap", {visit_visit, 0}, {visit_target, 0}, {visit_actor, 0}, {visit_rules, 0}, 0u, 4294967295u, 0x40600000u, 8, 0x3e800000u, 0u, 0u, 3u, 196608, -262144, 1u, {visit_owner, 0}, 4u, 0, 0, 16777216u, {visit_other, 0}, 0x00000000u, 1u, 3u, 1, 4, 0, 0},
    {"same type", {visit_visit, 0}, {visit_target, 0}, {visit_actor, 0}, {visit_rules, 0}, 0u, 3u, 0x40600000u, 8, 0x3e800000u, 0u, 0u, 3u, 196608, -262144, 1u, {visit_owner, 0}, 3u, 0, 0, 16777216u, {visit_other, 0}, 0x00000000u, 1u, 3u, 5, 0, 0, 0},
    {"idle", {visit_visit, 0}, {visit_target, 0}, {visit_actor, 0}, {visit_rules, 0}, 0u, 3u, 0x40600000u, 8, 0x3e800000u, 0u, 0u, 3u, 196608, -262144, 4u, {visit_owner, 0}, 4u, 0, 0, 16777216u, {visit_other, 0}, 0x00000000u, 1u, 3u, 5, 0, 0, 0},
    {"second bit", {visit_visit, 0}, {visit_target, 0}, {visit_actor, 0}, {visit_rules, 0}, 0u, 3u, 0x40600000u, 8, 0x3e800000u, 0u, 0u, 3u, 196608, -262144, 2u, {visit_owner, 0}, 4u, 0, 0, 16777216u, {visit_other, 0}, 0x00000000u, 1u, 3u, 5, 1, 0, 0},
    {"dead", {visit_visit, 0}, {visit_target, 0}, {visit_actor, 0}, {visit_rules, 0}, 0u, 3u, 0x40600000u, 8, 0x3e800000u, 0u, 0u, 3u, 196608, -262144, 1u, {visit_owner, 0}, 4u, 0, 0, 1u, {visit_other, 0}, 0x00000000u, 1u, 3u, 6, 0, 0, 0},
    {"held", {visit_visit, 0}, {visit_target, 0}, {visit_actor, 0}, {visit_rules, 0}, 0u, 3u, 0x40600000u, 8, 0x3e800000u, 0u, 0u, 3u, 196608, -262144, 1u, {visit_owner, 0}, 4u, 0, 0, 16781312u, {visit_other, 0}, 0x00000000u, 1u, 3u, 6, 0, 0, 0},
    {"building", {visit_visit, 0}, {visit_target, 0}, {visit_actor, 0}, {visit_rules, 0}, 0u, 3u, 0x40600000u, 8, 0x3e800000u, 0u, 0u, 3u, 196608, -262144, 1u, {visit_owner, 0}, 4u, 0, 0, 16777216u, {visit_other, 0}, 0x3f000000u, 1u, 3u, 6, 0, 0, 0},
    {"unordered", {visit_visit, 0}, {visit_target, 0}, {visit_actor, 0}, {visit_rules, 0}, 0u, 3u, 0x40600000u, 8, 0x3e800000u, 0u, 0u, 3u, 196608, -262144, 1u, {visit_owner, 0}, 4u, 0, 0, 16777216u, {visit_other, 0}, 0x7fc00000u, 1u, 3u, 6, 1, 0, 0},
    {"negative", {visit_visit, 0}, {visit_target, 0}, {visit_actor, 0}, {visit_rules, 0}, 0u, 3u, 0x40600000u, 8, 0x3e800000u, 0u, 0u, 3u, 196608, -262144, 1u, {visit_owner, 0}, 4u, 0, 0, 16777216u, {visit_other, 0}, 0xbf800000u, 1u, 3u, 7, 0, 0, 0},
    {"enemy", {visit_visit, 0}, {visit_target, 0}, {visit_actor, 0}, {visit_rules, 0}, 0u, 3u, 0x40600000u, 8, 0x3e800000u, 0u, 0u, 3u, 196608, -262144, 1u, {visit_owner, 0}, 4u, 0, 0, 16777216u, {visit_other, 0}, 0x00000000u, 0u, 3u, 7, 0, 0, 0},
    {"enemy only", {visit_visit, 0}, {visit_target, 0}, {visit_actor, 0}, {visit_rules, 0}, 0u, 3u, 0x40600000u, 8, 0x3e800000u, 1u, 0u, 3u, 196608, -262144, 1u, {visit_owner, 0}, 4u, 0, 0, 16777216u, {visit_other, 0}, 0x00000000u, 1u, 3u, 7, 0, 0, 0},
    {"enemy match", {visit_visit, 0}, {visit_target, 0}, {visit_actor, 0}, {visit_rules, 0}, 0u, 3u, 0x40600000u, 8, 0x3e800000u, 2u, 0u, 3u, 196608, -262144, 1u, {visit_owner, 0}, 4u, 0, 0, 16777216u, {visit_other, 0}, 0x00000000u, 0u, 3u, 7, 1, 0, 0},
    {"amount", {visit_visit, 0}, {visit_target, 0}, {visit_actor, 0}, {visit_rules, 0}, 1u, 3u, 0x40600000u, 8, 0x3e800000u, 0u, 0u, 3u, 196608, -262144, 1u, {visit_owner, 0}, 4u, 0, 0, 16777216u, {visit_other, 0}, 0x00000000u, 1u, 3u, 8, 0, 0, 1},
    {"factor", {visit_visit, 0}, {visit_target, 0}, {visit_actor, 0}, {visit_rules, 0}, 2u, 3u, 0x40600000u, 8, 0x3e800000u, 0u, 2u, 3u, 196608, -262144, 1u, {visit_owner, 0}, 4u, 0, 0, 16777216u, {visit_other, 0}, 0x00000000u, 1u, 3u, 8, 0, 1, 1},
    {"wide", {visit_visit, 0}, {visit_target, 0}, {visit_actor, 0}, {visit_rules, 0}, 1u, 7u, 0x40600000u, 8, 0x3e800000u, 0u, 0u, 3u, 2147483647, (-2147483647 - 1), 1u, {visit_owner, 0}, 4u, (-2147483647 - 1), 2147483647, 16777216u, {visit_other, 0}, 0x00000000u, 1u, 3u, 8, 0, 2, 1},
    {"fraction", {visit_visit, 0}, {visit_target, 0}, {visit_actor, 0}, {visit_rules, 0}, 1u, 9u, 0x3faf9db2u, 9, 0x3e960419u, 0u, 0u, 3u, 445222, -287423, 1u, {visit_owner, 0}, 4u, 0, 0, 16777216u, {visit_other, 0}, 0x00000000u, 1u, 3u, 8, 0, 3, 1},
    {"zero distance", {visit_visit, 0}, {visit_target, 0}, {visit_actor, 0}, {visit_rules, 0}, 1u, 1u, 0x40600000u, 8, 0x3e800000u, 0u, 0u, 3u, 196608, -262144, 1u, {visit_owner, 0}, 4u, 196608, -262144, 16777216u, {visit_other, 0}, 0x00000000u, 1u, 3u, 8, 0, 4, 1},
    {"lesser type", {visit_visit, 0}, {visit_target, 0}, {visit_actor, 0}, {visit_rules, 0}, 0u, 3u, 0x40600000u, 8, 0x3e800000u, 0u, 0u, 3u, 196608, -262144, 1u, {visit_owner, 0}, 2u, 0, 0, 16777216u, {visit_other, 0}, 0x00000000u, 1u, 3u, 8, 1, 5, 0},
    {"live with activity", {visit_visit, 0}, {visit_target, 0}, {visit_actor, 0}, {visit_rules, 0}, 0u, 3u, 0x40600000u, 8, 0x3e800000u, 0u, 0u, 3u, 196608, -262144, 1u, {visit_owner, 0}, 4u, 0, 0, 16777217u, {visit_other, 0}, 0x00000000u, 1u, 3u, 9, 1, 5, 0},
    {"small build", {visit_visit, 0}, {visit_target, 0}, {visit_actor, 0}, {visit_rules, 0}, 0u, 3u, 0x40600000u, 8, 0x3e800000u, 0u, 0u, 3u, 196608, -262144, 1u, {visit_owner, 0}, 4u, 0, 0, 16777216u, {visit_other, 0}, 0x38d1b717u, 1u, 3u, 10, 0, 5, 0},
    {"signed divisor", {visit_visit, 0}, {visit_target, 0}, {visit_actor, 0}, {visit_rules, 0}, 1u, 4294967295u, 0x40600000u, 8, 0x3e800000u, 0u, 0u, 3u, 196608, -262144, 1u, {visit_owner, 0}, 4u, 0, 0, 16777216u, {visit_other, 0}, 0x00000000u, 1u, 3u, 10, 0, 5, 1},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct VisitChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr VisitChange visit_changes[] = {
    {visit_visit, 16, 0x04},
    {visit_visit, 16, 0x00},
    {visit_visit, 17, 0x00},
    {visit_visit, 18, 0x00},
    {visit_visit, 19, 0x00},
    {visit_visit, 16, 0x04},
    {visit_visit, 16, 0x04},
    {visit_visit, 16, 0x04},
    {visit_visit, 16, 0x04},
    {visit_visit, 16, 0x04},
};
enum VisitCalled : uint8_t { visit_calls_repair };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct VisitCall {
    VisitCalled called{};
    uint8_t argument_count{};
    VisitRef arguments[4]{};
    VisitRef result{};
};
inline constexpr VisitCall visit_calls[] = {
    {visit_calls_repair, 4, {{visit_actor, 0}, {visit_target, 0}, {-1, 1062644395}, {-1, 1}}, {-1, 0}},
    {visit_calls_repair, 4, {{visit_actor, 0}, {visit_target, 0}, {-1, 1064217259}, {-1, 1}}, {-1, 0}},
    {visit_calls_repair, 4, {{visit_actor, 0}, {visit_target, 0}, {-1, 1040187460}, {-1, 1}}, {-1, 0}},
    {visit_calls_repair, 4, {{visit_actor, 0}, {visit_target, 0}, {-1, 1041294793}, {-1, 1}}, {-1, 0}},
    {visit_calls_repair, 4, {{visit_actor, 0}, {visit_target, 0}, {-1, 1063256064}, {-1, 1}}, {-1, 0}},
    {visit_calls_repair, 4, {{visit_actor, 0}, {visit_target, 0}, {-1, 3223388160}, {-1, 1}}, {-1, 0}},
};
// End of reference cases yvmvpmrgqv.
// Reference cases, generated: set gpryxgrpyw, 8 cases. Do not edit by hand.
enum DamageBuffer : int8_t { damage_weapon, damage_table, damage_head, damage_root, damage_left, damage_right, damage_nil, damage_unit };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DamageRef {
    int8_t buffer{};
    int64_t offset{};
};
struct DamageCase {
    const char* name{};
    DamageRef source{};
    uint32_t key{};
    DamageRef weapon_tree{};
    uint16_t weapon_fallback{};
    DamageRef table_head{};
    DamageRef table_nil{};
    DamageRef head_left{};
    DamageRef head_parent{};
    DamageRef head_right{};
    uint32_t head_key{};
    int32_t head_amount{};
    DamageRef root_left{};
    DamageRef root_parent{};
    DamageRef root_right{};
    uint32_t root_key{};
    int32_t root_amount{};
    DamageRef left_left{};
    DamageRef left_parent{};
    DamageRef left_right{};
    uint32_t left_key{};
    int32_t left_amount{};
    DamageRef right_left{};
    DamageRef right_parent{};
    DamageRef right_right{};
    uint32_t right_key{};
    int32_t right_amount{};
    uint32_t unit_key{};
    uint32_t result{};
};
inline constexpr DamageCase damage_cases[] = {
    {"root", {damage_weapon, 0}, 2147483648u, {damage_table, 0}, 65531u, {damage_head, 0}, {damage_nil, 0}, {-1, 0}, {damage_root, 0}, {-1, 0}, 0u, 0, {damage_left, 0}, {-1, 0}, {damage_right, 0}, 2147483648u, -2, {damage_nil, 0}, {-1, 0}, {damage_nil, 0}, 0u, 123456, {damage_nil, 0}, {-1, 0}, {damage_nil, 0}, 4294967294u, 0, 0u, 4294967294u},
    {"left", {damage_weapon, 0}, 0u, {damage_table, 0}, 65531u, {damage_head, 0}, {damage_nil, 0}, {-1, 0}, {damage_root, 0}, {-1, 0}, 0u, 0, {damage_left, 0}, {-1, 0}, {damage_right, 0}, 2147483648u, -2, {damage_nil, 0}, {-1, 0}, {damage_nil, 0}, 0u, 123456, {damage_nil, 0}, {-1, 0}, {damage_nil, 0}, 4294967294u, 0, 0u, 123456u},
    {"right", {damage_weapon, 0}, 4294967294u, {damage_table, 0}, 65531u, {damage_head, 0}, {damage_nil, 0}, {-1, 0}, {damage_root, 0}, {-1, 0}, 0u, 0, {damage_left, 0}, {-1, 0}, {damage_right, 0}, 2147483648u, -2, {damage_nil, 0}, {-1, 0}, {damage_nil, 0}, 0u, 123456, {damage_nil, 0}, {-1, 0}, {damage_nil, 0}, 4294967294u, 0, 0u, 0u},
    {"gap", {damage_weapon, 0}, 3u, {damage_table, 0}, 65531u, {damage_head, 0}, {damage_nil, 0}, {-1, 0}, {damage_root, 0}, {-1, 0}, 0u, 0, {damage_left, 0}, {-1, 0}, {damage_right, 0}, 2147483648u, -2, {damage_nil, 0}, {-1, 0}, {damage_nil, 0}, 0u, 123456, {damage_nil, 0}, {-1, 0}, {damage_nil, 0}, 4294967294u, 0, 0u, 65531u},
    {"end", {damage_weapon, 0}, 4294967295u, {damage_table, 0}, 65531u, {damage_head, 0}, {damage_nil, 0}, {-1, 0}, {damage_root, 0}, {-1, 0}, 0u, 0, {damage_left, 0}, {-1, 0}, {damage_right, 0}, 2147483648u, -2, {damage_nil, 0}, {-1, 0}, {damage_nil, 0}, 0u, 123456, {damage_nil, 0}, {-1, 0}, {damage_nil, 0}, 4294967294u, 0, 0u, 65531u},
    {"absent", {damage_weapon, 0}, 1u, {-1, 0}, 65531u, {damage_head, 0}, {damage_nil, 0}, {-1, 0}, {damage_root, 0}, {-1, 0}, 0u, 0, {damage_left, 0}, {-1, 0}, {damage_right, 0}, 2147483648u, -2, {damage_nil, 0}, {-1, 0}, {damage_nil, 0}, 0u, 123456, {damage_nil, 0}, {-1, 0}, {damage_nil, 0}, 4294967294u, 0, 0u, 65531u},
    {"empty", {damage_weapon, 0}, 2u, {damage_table, 0}, 65531u, {damage_head, 0}, {damage_nil, 0}, {-1, 0}, {damage_nil, 0}, {-1, 0}, 0u, 0, {damage_left, 0}, {-1, 0}, {damage_right, 0}, 2147483648u, -2, {damage_nil, 0}, {-1, 0}, {damage_nil, 0}, 0u, 123456, {damage_nil, 0}, {-1, 0}, {damage_nil, 0}, 4294967294u, 0, 0u, 65531u},
    {"no unit", {damage_weapon, 0}, 99u, {damage_table, 0}, 65531u, {damage_head, 0}, {damage_nil, 0}, {-1, 0}, {damage_root, 0}, {-1, 0}, 0u, 0, {damage_left, 0}, {-1, 0}, {damage_right, 0}, 2147483648u, -2, {damage_nil, 0}, {-1, 0}, {damage_nil, 0}, 0u, 123456, {damage_nil, 0}, {-1, 0}, {damage_nil, 0}, 4294967294u, 0, 0u, 65531u},
};
// End of reference cases gpryxgrpyw.
// Reference cases, generated: set pnkgnsnhhx, 8 cases. Do not edit by hand.
enum LookupBuffer : int8_t { lookup_weapon, lookup_table, lookup_head, lookup_root, lookup_left, lookup_right, lookup_nil, lookup_unit };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct LookupRef {
    int8_t buffer{};
    int64_t offset{};
};
struct LookupCase {
    const char* name{};
    LookupRef source{};
    LookupRef target{};
    LookupRef weapon_tree{};
    uint16_t weapon_fallback{};
    LookupRef table_head{};
    LookupRef table_nil{};
    LookupRef head_left{};
    LookupRef head_parent{};
    LookupRef head_right{};
    uint32_t head_key{};
    int32_t head_amount{};
    LookupRef root_left{};
    LookupRef root_parent{};
    LookupRef root_right{};
    uint32_t root_key{};
    int32_t root_amount{};
    LookupRef left_left{};
    LookupRef left_parent{};
    LookupRef left_right{};
    uint32_t left_key{};
    int32_t left_amount{};
    LookupRef right_left{};
    LookupRef right_parent{};
    LookupRef right_right{};
    uint32_t right_key{};
    int32_t right_amount{};
    uint32_t unit_key{};
    uint32_t result{};
};
inline constexpr LookupCase lookup_cases[] = {
    {"root", {lookup_weapon, 0}, {lookup_unit, 0}, {lookup_table, 0}, 65531u, {lookup_head, 0}, {lookup_nil, 0}, {-1, 0}, {lookup_root, 0}, {-1, 0}, 0u, 0, {lookup_left, 0}, {-1, 0}, {lookup_right, 0}, 2147483648u, -2, {lookup_nil, 0}, {-1, 0}, {lookup_nil, 0}, 0u, 123456, {lookup_nil, 0}, {-1, 0}, {lookup_nil, 0}, 4294967294u, 0, 2147483648u, 4294967294u},
    {"left", {lookup_weapon, 0}, {lookup_unit, 0}, {lookup_table, 0}, 65531u, {lookup_head, 0}, {lookup_nil, 0}, {-1, 0}, {lookup_root, 0}, {-1, 0}, 0u, 0, {lookup_left, 0}, {-1, 0}, {lookup_right, 0}, 2147483648u, -2, {lookup_nil, 0}, {-1, 0}, {lookup_nil, 0}, 0u, 123456, {lookup_nil, 0}, {-1, 0}, {lookup_nil, 0}, 4294967294u, 0, 0u, 123456u},
    {"right", {lookup_weapon, 0}, {lookup_unit, 0}, {lookup_table, 0}, 65531u, {lookup_head, 0}, {lookup_nil, 0}, {-1, 0}, {lookup_root, 0}, {-1, 0}, 0u, 0, {lookup_left, 0}, {-1, 0}, {lookup_right, 0}, 2147483648u, -2, {lookup_nil, 0}, {-1, 0}, {lookup_nil, 0}, 0u, 123456, {lookup_nil, 0}, {-1, 0}, {lookup_nil, 0}, 4294967294u, 0, 4294967294u, 0u},
    {"gap", {lookup_weapon, 0}, {lookup_unit, 0}, {lookup_table, 0}, 65531u, {lookup_head, 0}, {lookup_nil, 0}, {-1, 0}, {lookup_root, 0}, {-1, 0}, 0u, 0, {lookup_left, 0}, {-1, 0}, {lookup_right, 0}, 2147483648u, -2, {lookup_nil, 0}, {-1, 0}, {lookup_nil, 0}, 0u, 123456, {lookup_nil, 0}, {-1, 0}, {lookup_nil, 0}, 4294967294u, 0, 3u, 65531u},
    {"end", {lookup_weapon, 0}, {lookup_unit, 0}, {lookup_table, 0}, 65531u, {lookup_head, 0}, {lookup_nil, 0}, {-1, 0}, {lookup_root, 0}, {-1, 0}, 0u, 0, {lookup_left, 0}, {-1, 0}, {lookup_right, 0}, 2147483648u, -2, {lookup_nil, 0}, {-1, 0}, {lookup_nil, 0}, 0u, 123456, {lookup_nil, 0}, {-1, 0}, {lookup_nil, 0}, 4294967294u, 0, 4294967295u, 65531u},
    {"absent", {lookup_weapon, 0}, {lookup_unit, 0}, {-1, 0}, 65531u, {lookup_head, 0}, {lookup_nil, 0}, {-1, 0}, {lookup_root, 0}, {-1, 0}, 0u, 0, {lookup_left, 0}, {-1, 0}, {lookup_right, 0}, 2147483648u, -2, {lookup_nil, 0}, {-1, 0}, {lookup_nil, 0}, 0u, 123456, {lookup_nil, 0}, {-1, 0}, {lookup_nil, 0}, 4294967294u, 0, 1u, 65531u},
    {"empty", {lookup_weapon, 0}, {lookup_unit, 0}, {lookup_table, 0}, 65531u, {lookup_head, 0}, {lookup_nil, 0}, {-1, 0}, {lookup_nil, 0}, {-1, 0}, 0u, 0, {lookup_left, 0}, {-1, 0}, {lookup_right, 0}, 2147483648u, -2, {lookup_nil, 0}, {-1, 0}, {lookup_nil, 0}, 0u, 123456, {lookup_nil, 0}, {-1, 0}, {lookup_nil, 0}, 4294967294u, 0, 2u, 65531u},
    {"no unit", {lookup_weapon, 0}, {-1, 0}, {lookup_table, 0}, 65531u, {lookup_head, 0}, {lookup_nil, 0}, {-1, 0}, {lookup_root, 0}, {-1, 0}, 0u, 0, {lookup_left, 0}, {-1, 0}, {lookup_right, 0}, 2147483648u, -2, {lookup_nil, 0}, {-1, 0}, {lookup_nil, 0}, 0u, 123456, {lookup_nil, 0}, {-1, 0}, {lookup_nil, 0}, 4294967294u, 0, 99u, 0u},
};
// End of reference cases pnkgnsnhhx.
// Reference cases, generated: set ynvxjkypqz, 8 cases. Do not edit by hand.
enum CategoryBuffer : int8_t { category_weapon, category_table, category_head, category_root, category_left, category_right, category_nil, category_unit, category_first, category_second };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CategoryRef {
    int8_t buffer{};
    int64_t offset{};
};
struct CategoryCase {
    const char* name{};
    CategoryRef source{};
    CategoryRef target{};
    CategoryRef weapon_tree{};
    uint16_t weapon_fallback{};
    CategoryRef table_head{};
    CategoryRef table_nil{};
    CategoryRef head_left{};
    CategoryRef head_parent{};
    CategoryRef head_right{};
    uint32_t head_key{};
    int32_t head_amount{};
    CategoryRef root_left{};
    CategoryRef root_parent{};
    CategoryRef root_right{};
    uint32_t root_key{};
    int32_t root_amount{};
    CategoryRef left_left{};
    CategoryRef left_parent{};
    CategoryRef left_right{};
    uint32_t left_key{};
    int32_t left_amount{};
    CategoryRef right_left{};
    CategoryRef right_parent{};
    CategoryRef right_right{};
    uint32_t right_key{};
    int32_t right_amount{};
    CategoryRef unit_definition{};
    uint32_t first_category{};
    uint32_t second_category{};
    uint32_t result{};
};
inline constexpr CategoryCase category_cases[] = {
    {"root", {category_weapon, 0}, {category_unit, 0}, {category_table, 0}, 65531u, {category_head, 0}, {category_nil, 0}, {-1, 0}, {category_root, 0}, {-1, 0}, 0u, 0, {category_left, 0}, {-1, 0}, {category_right, 0}, 2147483648u, -2, {category_nil, 0}, {-1, 0}, {category_nil, 0}, 0u, 123456, {category_nil, 0}, {-1, 0}, {category_nil, 0}, 4294967294u, 0, {category_first, 0}, 2147483648u, 0u, 4294967294u},
    {"left", {category_weapon, 0}, {category_unit, 0}, {category_table, 0}, 65531u, {category_head, 0}, {category_nil, 0}, {-1, 0}, {category_root, 0}, {-1, 0}, 0u, 0, {category_left, 0}, {-1, 0}, {category_right, 0}, 2147483648u, -2, {category_nil, 0}, {-1, 0}, {category_nil, 0}, 0u, 123456, {category_nil, 0}, {-1, 0}, {category_nil, 0}, 4294967294u, 0, {category_second, 0}, 2147483648u, 0u, 123456u},
    {"right", {category_weapon, 0}, {category_unit, 0}, {category_table, 0}, 65531u, {category_head, 0}, {category_nil, 0}, {-1, 0}, {category_root, 0}, {-1, 0}, 0u, 0, {category_left, 0}, {-1, 0}, {category_right, 0}, 2147483648u, -2, {category_nil, 0}, {-1, 0}, {category_nil, 0}, 0u, 123456, {category_nil, 0}, {-1, 0}, {category_nil, 0}, 4294967294u, 0, {category_first, 0}, 4294967294u, 0u, 0u},
    {"gap", {category_weapon, 0}, {category_unit, 0}, {category_table, 0}, 65531u, {category_head, 0}, {category_nil, 0}, {-1, 0}, {category_root, 0}, {-1, 0}, 0u, 0, {category_left, 0}, {-1, 0}, {category_right, 0}, 2147483648u, -2, {category_nil, 0}, {-1, 0}, {category_nil, 0}, 0u, 123456, {category_nil, 0}, {-1, 0}, {category_nil, 0}, 4294967294u, 0, {category_second, 0}, 2147483648u, 3u, 65531u},
    {"end", {category_weapon, 0}, {category_unit, 0}, {category_table, 0}, 65531u, {category_head, 0}, {category_nil, 0}, {-1, 0}, {category_root, 0}, {-1, 0}, 0u, 0, {category_left, 0}, {-1, 0}, {category_right, 0}, 2147483648u, -2, {category_nil, 0}, {-1, 0}, {category_nil, 0}, 0u, 123456, {category_nil, 0}, {-1, 0}, {category_nil, 0}, 4294967294u, 0, {category_first, 0}, 4294967295u, 0u, 65531u},
    {"absent", {category_weapon, 0}, {category_unit, 0}, {-1, 0}, 65531u, {category_head, 0}, {category_nil, 0}, {-1, 0}, {category_root, 0}, {-1, 0}, 0u, 0, {category_left, 0}, {-1, 0}, {category_right, 0}, 2147483648u, -2, {category_nil, 0}, {-1, 0}, {category_nil, 0}, 0u, 123456, {category_nil, 0}, {-1, 0}, {category_nil, 0}, 4294967294u, 0, {category_second, 0}, 2147483648u, 1u, 65531u},
    {"empty", {category_weapon, 0}, {category_unit, 0}, {category_table, 0}, 65531u, {category_head, 0}, {category_nil, 0}, {-1, 0}, {category_nil, 0}, {-1, 0}, 0u, 0, {category_left, 0}, {-1, 0}, {category_right, 0}, 2147483648u, -2, {category_nil, 0}, {-1, 0}, {category_nil, 0}, 0u, 123456, {category_nil, 0}, {-1, 0}, {category_nil, 0}, 4294967294u, 0, {category_first, 0}, 2u, 0u, 65531u},
    {"no unit", {category_weapon, 0}, {-1, 0}, {category_table, 0}, 65531u, {category_head, 0}, {category_nil, 0}, {-1, 0}, {category_root, 0}, {-1, 0}, 0u, 0, {category_left, 0}, {-1, 0}, {category_right, 0}, 2147483648u, -2, {category_nil, 0}, {-1, 0}, {category_nil, 0}, 0u, 123456, {category_nil, 0}, {-1, 0}, {category_nil, 0}, 4294967294u, 0, {category_second, 0}, 2147483648u, 99u, 0u},
};
// End of reference cases ynvxjkypqz.
// Reference cases, generated: set yhzqqhkqpz, 6 cases. Do not edit by hand.
enum LatchBuffer : int8_t { latch_game };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct LatchRef {
    int8_t buffer{};
    int64_t offset{};
};
struct LatchCase {
    const char* name{};
    uint32_t keep{};
    uint8_t game_mode{};
    uint32_t game_flags{};
    LatchRef match{};
    /// Index into latch_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into latch_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr LatchCase latch_cases[] = {
    {"keep", 4u, 9u, 2147483650u, {latch_game, 0}, 0, 1, 0, 0},
    {"zero", 0u, 9u, 64u, {latch_game, 0}, 1, 2, 0, 1},
    {"locked", 1u, 9u, 256u, {latch_game, 0}, 3, 1, 1, 1},
    {"set", 1u, 9u, 64u, {latch_game, 0}, 4, 0, 2, 0},
    {"other", 2u, 9u, 1u, {latch_game, 0}, 4, 1, 2, 0},
    {"empty", 1u, 9u, 0u, {latch_game, 0}, 5, 1, 2, 0},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct LatchChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr LatchChange latch_changes[] = {
    {latch_game, 95795, 0x42},
    {latch_game, 95788, 0x01},
    {latch_game, 95795, 0x00},
    {latch_game, 95788, 0x01},
    {latch_game, 95795, 0x41},
    {latch_game, 95795, 0x40},
};
enum LatchCalled : uint8_t { latch_calls_reset };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct LatchCall {
    LatchCalled called{};
    uint8_t argument_count{};
    LatchRef arguments[1]{};
    LatchRef result{};
};
inline constexpr LatchCall latch_calls[] = {
    {latch_calls_reset, 0, {}, {-1, 0}},
    {latch_calls_reset, 0, {}, {-1, 0}},
};
// End of reference cases yhzqqhkqpz.
// Reference cases, generated: set tkvrjjnqnx, 8 cases. Do not edit by hand.
enum ChooseBuffer : int8_t { choose_game, choose_gesture };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ChooseRef {
    int8_t buffer{};
    int64_t offset{};
};
struct ChooseCase {
    const char* name{};
    uint32_t scratch{};
    ChooseRef gesture_ref{};
    uint8_t game_mode{};
    uint32_t game_flags{};
    int32_t game_x{};
    int32_t game_z{};
    int32_t game_y{};
    uint32_t gesture_flags{};
    ChooseRef match{};
    /// Index into choose_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into choose_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr ChooseCase choose_cases[] = {
    {"none", 305420287u, {choose_gesture, 0}, 1u, 0u, 100, -200, 300, 0u, {choose_game, 0}, 0, 0, 0, 4},
    {"select", 305420287u, {choose_gesture, 0}, 6u, 0u, 100, -200, 300, 0u, {choose_game, 0}, 0, 0, 4, 2},
    {"refused", 305420287u, {choose_gesture, 0}, 9u, 0u, 100, -200, 300, 0u, {choose_game, 0}, 0, 0, 6, 5},
    {"drag", 305420287u, {choose_gesture, 0}, 5u, 0u, 100, -200, 300, 4u, {choose_game, 0}, 0, 0, 11, 3},
    {"move", 305420287u, {choose_gesture, 0}, 1u, 24u, 100, -200, 300, 4u, {choose_game, 0}, 0, 1, 14, 3},
    {"reset", 305420287u, {choose_gesture, 0}, 3u, 0u, 100, -200, 300, 3u, {choose_game, 0}, 1, 1, 17, 4},
    {"blocked", 305420287u, {choose_gesture, 0}, 12u, 256u, 100, -200, 300, 4u, {choose_game, 0}, 2, 1, 21, 4},
    {"again", 305420287u, {choose_gesture, 0}, 6u, 0u, 100, -200, 300, 5u, {choose_game, 0}, 3, 1, 25, 3},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ChooseChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr ChooseChange choose_changes[] = {
    {choose_game, 95795, 0x58},
    {choose_game, 95788, 0x01},
    {choose_game, 95788, 0x01},
    {choose_game, 95795, 0x40},
};
enum ChooseCalled : uint8_t { choose_calls_count, choose_calls_allow, choose_calls_issue, choose_calls_reset, choose_calls_drag, choose_calls_clear, choose_calls_show };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ChooseCall {
    ChooseCalled called{};
    uint8_t argument_count{};
    ChooseRef arguments[7]{};
    ChooseRef result{};
};
inline constexpr ChooseCall choose_calls[] = {
    {choose_calls_count, 0, {}, {-1, 0}},
    {choose_calls_drag, 1, {{choose_gesture, 0}}, {-1, 0}},
    {choose_calls_clear, 0, {}, {-1, 0}},
    {choose_calls_show, 0, {}, {-1, 0}},
    {choose_calls_count, 0, {}, {-1, 0}},
    {choose_calls_drag, 1, {{choose_gesture, 0}}, {-1, 1}},
    {choose_calls_count, 0, {}, {-1, 1}},
    {choose_calls_allow, 1, {{-1, 305420041}}, {-1, 0}},
    {choose_calls_drag, 1, {{choose_gesture, 0}}, {-1, 0}},
    {choose_calls_clear, 0, {}, {-1, 0}},
    {choose_calls_show, 0, {}, {-1, 0}},
    {choose_calls_count, 0, {}, {-1, 1}},
    {choose_calls_allow, 1, {{-1, 305420037}}, {-1, 0}},
    {choose_calls_drag, 1, {{choose_gesture, 0}}, {-1, 1}},
    {choose_calls_count, 0, {}, {-1, 1}},
    {choose_calls_allow, 1, {{-1, 305420033}}, {-1, 1}},
    {choose_calls_issue, 7, {{choose_gesture, 0}, {-1, 305420033}, {-1, 305420032}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 1}}, {-1, 0}},
    {choose_calls_count, 0, {}, {-1, 2}},
    {choose_calls_allow, 1, {{-1, 305420035}}, {-1, 1}},
    {choose_calls_issue, 7, {{choose_gesture, 0}, {-1, 305420035}, {-1, 305420032}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 1}}, {-1, 0}},
    {choose_calls_reset, 0, {}, {-1, 0}},
    {choose_calls_count, 0, {}, {-1, 1}},
    {choose_calls_allow, 1, {{-1, 305420044}}, {-1, 1}},
    {choose_calls_issue, 7, {{choose_gesture, 0}, {-1, 305420044}, {-1, 305420032}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 1}}, {-1, 0}},
    {choose_calls_reset, 0, {}, {-1, 0}},
    {choose_calls_count, 0, {}, {-1, 1}},
    {choose_calls_allow, 1, {{-1, 305420038}}, {-1, 1}},
    {choose_calls_issue, 7, {{choose_gesture, 0}, {-1, 305420038}, {-1, 305420032}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 1}}, {-1, 0}},
};
// End of reference cases tkvrjjnqnx.
// Reference cases, generated: set xxyrgnmmmk, 9 cases. Do not edit by hand.
enum DispatchBuffer : int8_t { dispatch_game, dispatch_gesture, dispatch_root, dispatch_settings };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DispatchRef {
    int8_t buffer{};
    int64_t offset{};
};
struct DispatchCase {
    const char* name{};
    uint32_t scratch{};
    DispatchRef gesture_ref{};
    uint8_t game_mode{};
    uint32_t game_flags{};
    int32_t game_x{};
    int32_t game_z{};
    int32_t game_y{};
    uint32_t gesture_flags{};
    DispatchRef root_settings{};
    uint8_t settings_plain{};
    DispatchRef match{};
    DispatchRef config{};
    /// Index into dispatch_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into dispatch_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr DispatchCase dispatch_cases[] = {
    {"toggle", 305420287u, {dispatch_gesture, 0}, 1u, 0u, 100, -200, 300, 4u, {dispatch_settings, 0}, 0u, {dispatch_game, 0}, {dispatch_root, 0}, 0, 0, 0, 2},
    {"before", 305420287u, {dispatch_gesture, 0}, 6u, 0u, 100, -200, 300, 4u, {dispatch_settings, 0}, 0u, {dispatch_game, 0}, {dispatch_root, 0}, 0, 1, 2, 2},
    {"after", 305420287u, {dispatch_gesture, 0}, 3u, 0u, 100, -200, 300, 0u, {dispatch_settings, 0}, 0u, {dispatch_game, 0}, {dispatch_root, 0}, 1, 1, 4, 3},
    {"clear", 305420287u, {dispatch_gesture, 0}, 1u, 0u, 100, -200, 300, 0u, {dispatch_settings, 0}, 0u, {dispatch_game, 0}, {dispatch_root, 0}, 2, 0, 7, 3},
    {"other", 305420287u, {dispatch_gesture, 0}, 2u, 0u, 100, -200, 300, 1u, {dispatch_settings, 0}, 0u, {dispatch_game, 0}, {dispatch_root, 0}, 2, 0, 10, 1},
    {"disabled", 305420287u, {dispatch_gesture, 0}, 1u, 0u, 100, -200, 300, 0u, {dispatch_settings, 0}, 1u, {dispatch_game, 0}, {dispatch_root, 0}, 2, 0, 11, 1},
    {"zero", 305420287u, {dispatch_gesture, 0}, 1u, 0u, 100, -200, 300, 1u, {dispatch_settings, 0}, 0u, {dispatch_game, 0}, {dispatch_root, 0}, 2, 0, 12, 3},
    {"odd", 305420287u, {dispatch_gesture, 0}, 1u, 0u, 100, -200, 300, 5u, {dispatch_settings, 0}, 1u, {dispatch_game, 0}, {dispatch_root, 0}, 2, 1, 15, 2},
    {"alternate", 305420287u, {dispatch_gesture, 0}, 0u, 0u, 100, -200, 300, 0u, {dispatch_settings, 0}, 0u, {dispatch_game, 0}, {dispatch_root, 0}, 3, 0, 17, 1},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct DispatchChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr DispatchChange dispatch_changes[] = {
    {dispatch_game, 95795, 0x40},
    {dispatch_game, 95788, 0x01},
    {dispatch_game, 95795, 0x40},
};
enum DispatchCalled : uint8_t { dispatch_calls_cursor, dispatch_calls_toggle, dispatch_calls_issue, dispatch_calls_reset, dispatch_calls_clear, dispatch_calls_show };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct DispatchCall {
    DispatchCalled called{};
    uint8_t argument_count{};
    DispatchRef arguments[7]{};
    DispatchRef result{};
};
inline constexpr DispatchCall dispatch_calls[] = {
    {dispatch_calls_cursor, 0, {}, {-1, 15}},
    {dispatch_calls_toggle, 1, {{dispatch_gesture, 0}}, {-1, 0}},
    {dispatch_calls_cursor, 0, {}, {-1, 14}},
    {dispatch_calls_issue, 7, {{dispatch_gesture, 0}, {dispatch_game, 6}, {-1, 305420032}, {dispatch_game, 95764}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {dispatch_calls_cursor, 0, {}, {-1, 16}},
    {dispatch_calls_issue, 7, {{dispatch_gesture, 0}, {dispatch_game, 3}, {-1, 305420032}, {dispatch_game, 95764}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {dispatch_calls_reset, 0, {}, {-1, 0}},
    {dispatch_calls_cursor, 0, {}, {-1, 17}},
    {dispatch_calls_clear, 0, {}, {-1, 0}},
    {dispatch_calls_show, 0, {}, {-1, 0}},
    {dispatch_calls_cursor, 0, {}, {-1, 18}},
    {dispatch_calls_cursor, 0, {}, {-1, 19}},
    {dispatch_calls_cursor, 0, {}, {-1, 0}},
    {dispatch_calls_issue, 7, {{dispatch_gesture, 0}, {dispatch_game, 1}, {-1, 305420032}, {dispatch_game, 95764}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {dispatch_calls_reset, 0, {}, {-1, 0}},
    {dispatch_calls_cursor, 0, {}, {-1, 1}},
    {dispatch_calls_issue, 7, {{dispatch_gesture, 0}, {dispatch_game, 1}, {-1, 305420032}, {dispatch_game, 95764}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {dispatch_calls_cursor, 0, {}, {-1, 17}},
};
// End of reference cases xxyrgnmmmk.
// Reference cases, generated: set ntzsmwxhpk, 12 cases. Do not edit by hand.
enum StoredBuffer : int8_t { stored_game, stored_gesture, stored_root, stored_settings };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct StoredRef {
    int8_t buffer{};
    int64_t offset{};
};
struct StoredCase {
    const char* name{};
    StoredRef gesture_ref{};
    uint32_t ecx{};
    uint8_t game_mode{};
    uint32_t game_flags{};
    int32_t game_x{};
    int32_t game_z{};
    int32_t game_y{};
    uint32_t gesture_flags{};
    StoredRef root_settings{};
    uint8_t settings_plain{};
    StoredRef match{};
    StoredRef config{};
    /// Index into stored_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr StoredCase stored_cases[] = {
    {"on", {stored_gesture, 0}, 305419896u, 9u, 4u, 100, -200, 300, 5u, {stored_settings, 0}, 0u, {stored_game, 0}, {stored_root, 0}, 0, 1},
    {"plain", {stored_gesture, 0}, 305419896u, 9u, 4u, 100, -200, 300, 5u, {stored_settings, 0}, 1u, {stored_game, 0}, {stored_root, 0}, 1, 0},
    {"off", {stored_gesture, 0}, 305419896u, 9u, 0u, 100, -200, 300, 5u, {stored_settings, 0}, 0u, {stored_game, 0}, {stored_root, 0}, 1, 0},
    {"other", {stored_gesture, 0}, 305419896u, 9u, 1u, 100, -200, 300, 5u, {stored_settings, 0}, 0u, {stored_game, 0}, {stored_root, 0}, 1, 0},
    {"both", {stored_gesture, 0}, 305419896u, 9u, 5u, 100, -200, 300, 5u, {stored_settings, 0}, 0u, {stored_game, 0}, {stored_root, 0}, 1, 1},
    {"high", {stored_gesture, 0}, 305419896u, 9u, 4u, 100, -200, 300, 5u, {stored_settings, 0}, 2u, {stored_game, 0}, {stored_root, 0}, 2, 0},
    {"zero_on", {stored_gesture, 0}, 0u, 9u, 4u, 100, -200, 300, 5u, {stored_settings, 0}, 0u, {stored_game, 0}, {stored_root, 0}, 2, 1},
    {"zero_plain", {stored_gesture, 0}, 0u, 9u, 4u, 100, -200, 300, 5u, {stored_settings, 0}, 1u, {stored_game, 0}, {stored_root, 0}, 3, 0},
    {"zero_off", {stored_gesture, 0}, 0u, 9u, 0u, 100, -200, 300, 5u, {stored_settings, 0}, 0u, {stored_game, 0}, {stored_root, 0}, 3, 0},
    {"zero_other", {stored_gesture, 0}, 0u, 9u, 1u, 100, -200, 300, 5u, {stored_settings, 0}, 0u, {stored_game, 0}, {stored_root, 0}, 3, 0},
    {"zero_both", {stored_gesture, 0}, 0u, 9u, 5u, 100, -200, 300, 5u, {stored_settings, 0}, 0u, {stored_game, 0}, {stored_root, 0}, 3, 1},
    {"zero_high", {stored_gesture, 0}, 0u, 9u, 4u, 100, -200, 300, 5u, {stored_settings, 0}, 2u, {stored_game, 0}, {stored_root, 0}, 4, 0},
};
enum StoredCalled : uint8_t { stored_calls_issue };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct StoredCall {
    StoredCalled called{};
    uint8_t argument_count{};
    StoredRef arguments[7]{};
    StoredRef result{};
};
inline constexpr StoredCall stored_calls[] = {
    {stored_calls_issue, 7, {{stored_gesture, 0}, {-1, 1}, {-1, 305419776}, {stored_game, 95764}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {stored_calls_issue, 7, {{stored_gesture, 0}, {-1, 1}, {-1, 305419776}, {stored_game, 95764}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {stored_calls_issue, 7, {{stored_gesture, 0}, {-1, 1}, {-1, 0}, {stored_game, 95764}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {stored_calls_issue, 7, {{stored_gesture, 0}, {-1, 1}, {-1, 0}, {stored_game, 95764}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
};
// End of reference cases ntzsmwxhpk.

// Reference cases, generated: set vmzjvgzght, 42 cases. Do not edit by hand.
enum SeatBuffer : int8_t { seat_game, seat_gesture, seat_units, seat_hot };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SeatRef {
    int8_t buffer{};
    int64_t offset{};
};
struct SeatCase {
    const char* name{};
    uint32_t scratch{};
    SeatRef gesture_ref{};
    uint8_t game_mode{};
    uint32_t game_flags{};
    int32_t game_x{};
    int32_t game_z{};
    int32_t game_y{};
    uint8_t game_seat{};
    SeatRef game_pool{};
    SeatRef game_end{};
    SeatRef game_begin{};
    SeatRef game_last{};
    int32_t game_view_x{};
    int32_t game_view_y{};
    SeatRef game_hot{};
    int32_t game_count{};
    int32_t game_x0{};
    int32_t game_z0{};
    int32_t game_y0{};
    int32_t game_x1{};
    int32_t game_z1{};
    int32_t game_y1{};
    uint32_t gesture_flags{};
    uint8_t units_seat0{};
    uint8_t units_seat4{};
    uint32_t units_flags0{};
    uint32_t units_flags1{};
    uint32_t units_flags2{};
    uint32_t units_flags3{};
    uint32_t units_flags4{};
    int32_t units_x1{};
    int32_t units_y1{};
    int32_t units_z1{};
    uint8_t units_seat1{};
    int32_t units_x2{};
    int32_t units_y2{};
    int32_t units_z2{};
    uint8_t units_seat2{};
    int32_t units_x3{};
    int32_t units_y3{};
    int32_t units_z3{};
    uint8_t units_seat3{};
    SeatRef units_carrier{};
    uint32_t units_follow{};
    uint32_t units_remaining{};
    uint16_t hot_ids[6]{};
    SeatRef match{};
    /// Index into seat_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into seat_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr SeatCase seat_cases[] = {
    {"first", 305419896u, {seat_gesture, 0}, 6u, 0u, 0, 0, 0, 1u, {seat_units, 0}, {seat_units, 1248}, {seat_units, 312}, {seat_units, 936}, 3, -8, {seat_hot, 0}, 0, 1376256, 393216, 2097152, 786432, -196608, 1179648, 4u, 0u, 0u, 0u, 16777264u, 0u, 0u, 0u, 786432, -196608, 1179648, 1u, 1376256, 131072, 1966080, 1u, 1179648, 262144, 2293760, 1u, {-1, 0}, 0u, 0u, {0u, 0u, 0u, 0u, 0u, 0u}, {seat_game, 0}, 0, 1, 0, 2},
    {"last", 305419896u, {seat_gesture, 0}, 6u, 0u, 0, 0, 0, 1u, {seat_units, 0}, {seat_units, 1248}, {seat_units, 312}, {seat_units, 936}, 3, -8, {seat_hot, 0}, 0, 1376256, 393216, 2097152, 786432, -196608, 1179648, 4u, 0u, 0u, 0u, 0u, 0u, 16777264u, 0u, 786432, -196608, 1179648, 1u, 1376256, 131072, 1966080, 1u, 1179648, 262144, 2293760, 1u, {-1, 0}, 0u, 0u, {0u, 0u, 0u, 0u, 0u, 0u}, {seat_game, 0}, 1, 1, 2, 2},
    {"single", 305419896u, {seat_gesture, 0}, 6u, 0u, 0, 0, 0, 1u, {seat_units, 0}, {seat_units, 1248}, {seat_units, 624}, {seat_units, 624}, 3, -8, {seat_hot, 0}, 0, 1376256, 393216, 2097152, 786432, -196608, 1179648, 4u, 0u, 0u, 0u, 0u, 16777264u, 0u, 0u, 786432, -196608, 1179648, 1u, 1376256, 131072, 1966080, 1u, 1179648, 262144, 2293760, 1u, {-1, 0}, 0u, 0u, {0u, 0u, 0u, 0u, 0u, 0u}, {seat_game, 0}, 2, 1, 4, 2},
    {"held", 305419896u, {seat_gesture, 0}, 6u, 0u, 0, 0, 0, 1u, {seat_units, 0}, {seat_units, 1248}, {seat_units, 312}, {seat_units, 936}, 3, -8, {seat_hot, 0}, 0, 1376256, 393216, 2097152, 786432, -196608, 1179648, 4u, 0u, 0u, 0u, 16781360u, 0u, 0u, 0u, 786432, -196608, 1179648, 1u, 1376256, 131072, 1966080, 1u, 1179648, 262144, 2293760, 1u, {-1, 0}, 0u, 0u, {0u, 0u, 0u, 0u, 0u, 0u}, {seat_game, 0}, 3, 1, 6, 1},
    {"dead", 305419896u, {seat_gesture, 0}, 6u, 0u, 0, 0, 0, 1u, {seat_units, 0}, {seat_units, 1248}, {seat_units, 312}, {seat_units, 936}, 3, -8, {seat_hot, 0}, 0, 1376256, 393216, 2097152, 786432, -196608, 1179648, 4u, 0u, 0u, 0u, 0u, 0u, 48u, 0u, 786432, -196608, 1179648, 1u, 1376256, 131072, 1966080, 1u, 1179648, 262144, 2293760, 1u, {-1, 0}, 0u, 0u, {0u, 0u, 0u, 0u, 0u, 0u}, {seat_game, 0}, 4, 0, 7, 1},
    {"outside", 305419896u, {seat_gesture, 0}, 6u, 0u, 0, 0, 0, 1u, {seat_units, 0}, {seat_units, 1248}, {seat_units, 312}, {seat_units, 936}, 3, -8, {seat_hot, 0}, 0, 1376256, 393216, 2097152, 786432, -196608, 1179648, 4u, 0u, 0u, 16777264u, 0u, 0u, 0u, 16777264u, 786432, -196608, 1179648, 1u, 1376256, 131072, 1966080, 1u, 1179648, 262144, 2293760, 1u, {-1, 0}, 0u, 0u, {0u, 0u, 0u, 0u, 0u, 0u}, {seat_game, 0}, 4, 2, 8, 1},
    {"empty", 305419896u, {seat_gesture, 0}, 6u, 0u, 0, 0, 0, 1u, {seat_units, 0}, {seat_units, 1248}, {seat_units, 936}, {seat_units, 624}, 3, -8, {seat_hot, 0}, 0, 1376256, 393216, 2097152, 786432, -196608, 1179648, 4u, 0u, 0u, 0u, 0u, 16777264u, 0u, 0u, 786432, -196608, 1179648, 1u, 1376256, 131072, 1966080, 1u, 1179648, 262144, 2293760, 1u, {-1, 0}, 0u, 0u, {0u, 0u, 0u, 0u, 0u, 0u}, {seat_game, 0}, 6, 1, 9, 1},
    {"select_last", 305419896u, {seat_gesture, 0}, 6u, 0u, 0, 0, 0, 1u, {seat_units, 0}, {seat_units, 1248}, {seat_units, 312}, {seat_units, 936}, 3, -8, {seat_hot, 0}, 0, 1376256, 393216, 2097152, 786432, -196608, 1179648, 0u, 0u, 0u, 0u, 16777248u, 16777248u, 16777248u, 0u, 786432, -196608, 1179648, 1u, 1376256, 131072, 1966080, 1u, 1179648, 262144, 2293760, 1u, {-1, 0}, 0u, 0u, {0u, 0u, 0u, 0u, 0u, 0u}, {seat_game, 0}, 7, 2, 10, 2},
    {"replace", 305419896u, {seat_gesture, 0}, 6u, 0u, 0, 0, 0, 1u, {seat_units, 0}, {seat_units, 1248}, {seat_units, 312}, {seat_units, 936}, 3, -8, {seat_hot, 0}, 0, 1376256, 393216, 2097152, 786432, -196608, 1179648, 0u, 0u, 0u, 0u, 16777248u, 16777248u, 16777264u, 0u, 786432, -196608, 1179648, 1u, 1376256, 131072, 1966080, 1u, 1179648, 262144, 2293760, 1u, {-1, 0}, 0u, 0u, {0u, 0u, 0u, 0u, 0u, 0u}, {seat_game, 0}, 9, 3, 12, 2},
    {"flip", 305419896u, {seat_gesture, 0}, 6u, 0u, 0, 0, 0, 1u, {seat_units, 0}, {seat_units, 1248}, {seat_units, 312}, {seat_units, 936}, 3, -8, {seat_hot, 0}, 0, 1376256, 393216, 2097152, 786432, -196608, 1179648, 4u, 0u, 0u, 0u, 16777264u, 16777248u, 16777264u, 0u, 786432, -196608, 1179648, 1u, 1376256, 131072, 1966080, 1u, 1179648, 262144, 2293760, 1u, {-1, 0}, 0u, 0u, {0u, 0u, 0u, 0u, 0u, 0u}, {seat_game, 0}, 12, 2, 14, 2},
    {"flip_off", 305419896u, {seat_gesture, 0}, 6u, 0u, 0, 0, 0, 1u, {seat_units, 0}, {seat_units, 1248}, {seat_units, 312}, {seat_units, 936}, 3, -8, {seat_hot, 0}, 0, 1376256, 393216, 2097152, 786432, -196608, 1179648, 4u, 0u, 0u, 0u, 16777264u, 16777264u, 16777248u, 0u, 786432, -196608, 1179648, 1u, 1376256, 131072, 1966080, 1u, 1179648, 262144, 2293760, 1u, {-1, 0}, 0u, 0u, {0u, 0u, 0u, 0u, 0u, 0u}, {seat_game, 0}, 14, 2, 16, 3},
    {"toggle_miss", 305419896u, {seat_gesture, 0}, 6u, 0u, 0, 0, 0, 1u, {seat_units, 0}, {seat_units, 1248}, {seat_units, 312}, {seat_units, 936}, 3, -8, {seat_hot, 0}, 0, 1376256, 393216, 2097152, 786432, -196608, 1179648, 4u, 0u, 0u, 0u, 0u, 0u, 16777264u, 0u, 786432, -196608, 1179648, 1u, 1376256, 131072, 1966080, 1u, 1179648, 262144, 2293760, 1u, {-1, 0}, 0u, 0u, {0u, 0u, 0u, 0u, 0u, 0u}, {seat_game, 0}, 16, 0, 19, 1},
    {"miss", 305419896u, {seat_gesture, 0}, 6u, 0u, 0, 0, 0, 1u, {seat_units, 0}, {seat_units, 1248}, {seat_units, 312}, {seat_units, 936}, 3, -8, {seat_hot, 0}, 0, 1376256, 393216, 2097152, 786432, -196608, 1179648, 0u, 0u, 0u, 0u, 0u, 0u, 16777264u, 0u, 786432, -196608, 1179648, 1u, 1376256, 131072, 1966080, 1u, 1179648, 262144, 2293760, 1u, {-1, 0}, 0u, 0u, {0u, 0u, 0u, 0u, 0u, 0u}, {seat_game, 0}, 16, 1, 20, 2},
    {"hold_and_drag", 305419896u, {seat_gesture, 0}, 6u, 0u, 0, 0, 0, 1u, {seat_units, 0}, {seat_units, 1248}, {seat_units, 312}, {seat_units, 936}, 3, -8, {seat_hot, 0}, 0, 1376256, 393216, 2097152, 786432, -196608, 1179648, 0u, 0u, 0u, 0u, 16781360u, 16777248u, 0u, 0u, 786432, -196608, 1179648, 1u, 1376256, 131072, 1966080, 1u, 1179648, 262144, 2293760, 1u, {-1, 0}, 0u, 0u, {0u, 0u, 0u, 0u, 0u, 0u}, {seat_game, 0}, 17, 2, 22, 1},
    {"plain_unselectable", 305419896u, {seat_gesture, 0}, 6u, 0u, 0, 0, 0, 1u, {seat_units, 0}, {seat_units, 1248}, {seat_units, 312}, {seat_units, 936}, 3, -8, {seat_hot, 0}, 0, 1376256, 393216, 2097152, 786432, -196608, 1179648, 0u, 0u, 0u, 0u, 16777216u, 0u, 0u, 0u, 786432, -196608, 1179648, 1u, 1376256, 131072, 1966080, 1u, 1179648, 262144, 2293760, 1u, {-1, 0}, 0u, 0u, {0u, 0u, 0u, 0u, 0u, 0u}, {seat_game, 0}, 19, 0, 23, 1},
    {"follow", 305419896u, {seat_gesture, 0}, 6u, 0u, 0, 0, 0, 1u, {seat_units, 0}, {seat_units, 1248}, {seat_units, 312}, {seat_units, 936}, 3, -8, {seat_hot, 0}, 0, 1376256, 393216, 2097152, 786432, -196608, 1179648, 0u, 0u, 0u, 0u, 16777248u, 0u, 0u, 0u, 786432, -196608, 1179648, 1u, 1376256, 131072, 1966080, 1u, 1179648, 262144, 2293760, 1u, {-1, 0}, 1u, 0u, {0u, 0u, 0u, 0u, 0u, 0u}, {seat_game, 0}, 19, 0, 24, 1},
    {"building", 305419896u, {seat_gesture, 0}, 6u, 0u, 0, 0, 0, 1u, {seat_units, 0}, {seat_units, 1248}, {seat_units, 312}, {seat_units, 936}, 3, -8, {seat_hot, 0}, 0, 1376256, 393216, 2097152, 786432, -196608, 1179648, 0u, 0u, 0u, 0u, 16777248u, 0u, 0u, 0u, 786432, -196608, 1179648, 1u, 1376256, 131072, 1966080, 1u, 1179648, 262144, 2293760, 1u, {-1, 0}, 0u, 1065353216u, {0u, 0u, 0u, 0u, 0u, 0u}, {seat_game, 0}, 19, 0, 25, 1},
    {"unordered", 305419896u, {seat_gesture, 0}, 6u, 0u, 0, 0, 0, 1u, {seat_units, 0}, {seat_units, 1248}, {seat_units, 312}, {seat_units, 936}, 3, -8, {seat_hot, 0}, 0, 1376256, 393216, 2097152, 786432, -196608, 1179648, 0u, 0u, 0u, 0u, 16777248u, 0u, 0u, 0u, 786432, -196608, 1179648, 1u, 1376256, 131072, 1966080, 1u, 1179648, 262144, 2293760, 1u, {-1, 0}, 0u, 2143289344u, {0u, 0u, 0u, 0u, 0u, 0u}, {seat_game, 0}, 19, 1, 26, 2},
    {"carried", 305419896u, {seat_gesture, 0}, 6u, 0u, 0, 0, 0, 1u, {seat_units, 0}, {seat_units, 1248}, {seat_units, 312}, {seat_units, 936}, 3, -8, {seat_hot, 0}, 0, 1376256, 393216, 2097152, 786432, -196608, 1179648, 0u, 0u, 0u, 0u, 16777248u, 0u, 0u, 16777216u, 786432, -196608, 1179648, 1u, 1376256, 131072, 1966080, 1u, 1179648, 262144, 2293760, 1u, {seat_units, 1248}, 0u, 0u, {0u, 0u, 0u, 0u, 0u, 0u}, {seat_game, 0}, 20, 0, 28, 1},
    {"airbase", 305419896u, {seat_gesture, 0}, 6u, 0u, 0, 0, 0, 1u, {seat_units, 0}, {seat_units, 1248}, {seat_units, 312}, {seat_units, 936}, 3, -8, {seat_hot, 0}, 0, 1376256, 393216, 2097152, 786432, -196608, 1179648, 0u, 0u, 0u, 0u, 16777248u, 0u, 0u, 67108864u, 786432, -196608, 1179648, 1u, 1376256, 131072, 1966080, 1u, 1179648, 262144, 2293760, 1u, {seat_units, 1248}, 0u, 0u, {0u, 0u, 0u, 0u, 0u, 0u}, {seat_game, 0}, 20, 1, 29, 2},
    {"visible", 305419896u, {seat_gesture, 0}, 6u, 0u, 0, 0, 0, 1u, {seat_units, 0}, {seat_units, 1248}, {seat_units, 312}, {seat_units, 936}, 3, -8, {seat_hot, 0}, 6, 1376256, 393216, 2097152, 786432, -196608, 1179648, 4u, 0u, 0u, 0u, 16777440u, 16777440u, 16777440u, 16777408u, 786432, -196608, 1179648, 1u, 1376256, 131072, 1966080, 0u, 1179648, 262144, 2293760, 1u, {-1, 0}, 0u, 0u, {0u, 1u, 2u, 3u, 4u, 6u}, {seat_game, 0}, 21, 4, 31, 1},
    {"bottom_right", 305419896u, {seat_gesture, 0}, 6u, 0u, 0, 0, 0, 1u, {seat_units, 0}, {seat_units, 1248}, {seat_units, 312}, {seat_units, 936}, 3, -8, {seat_hot, 0}, 0, 1376256, 393216, 2097152, 786432, -196608, 1179648, 0u, 0u, 0u, 0u, 16777248u, 0u, 0u, 0u, 1376256, 0, 1900544, 1u, 1376256, 131072, 1966080, 1u, 1179648, 262144, 2293760, 1u, {-1, 0}, 0u, 0u, {0u, 0u, 0u, 0u, 0u, 0u}, {seat_game, 0}, 25, 1, 32, 2},
    {"outside_left", 305419896u, {seat_gesture, 0}, 6u, 0u, 0, 0, 0, 1u, {seat_units, 0}, {seat_units, 1248}, {seat_units, 312}, {seat_units, 936}, 3, -8, {seat_hot, 0}, 0, 1376256, 393216, 2097152, 786432, -196608, 1179648, 0u, 0u, 0u, 0u, 16777248u, 0u, 0u, 0u, 720896, -196608, 1179648, 1u, 1376256, 131072, 1966080, 1u, 1179648, 262144, 2293760, 1u, {-1, 0}, 0u, 0u, {0u, 0u, 0u, 0u, 0u, 0u}, {seat_game, 0}, 26, 0, 34, 1},
    {"outside_top", 305419896u, {seat_gesture, 0}, 6u, 0u, 0, 0, 0, 1u, {seat_units, 0}, {seat_units, 1248}, {seat_units, 312}, {seat_units, 936}, 3, -8, {seat_hot, 0}, 0, 1376256, 393216, 2097152, 786432, -196608, 1179648, 0u, 0u, 0u, 0u, 16777248u, 0u, 0u, 0u, 786432, -196608, 1114112, 1u, 1376256, 131072, 1966080, 1u, 1179648, 262144, 2293760, 1u, {-1, 0}, 0u, 0u, {0u, 0u, 0u, 0u, 0u, 0u}, {seat_game, 0}, 26, 0, 35, 1},
    {"outside_right", 305419896u, {seat_gesture, 0}, 6u, 0u, 0, 0, 0, 1u, {seat_units, 0}, {seat_units, 1248}, {seat_units, 312}, {seat_units, 936}, 3, -8, {seat_hot, 0}, 0, 1376256, 393216, 2097152, 786432, -196608, 1179648, 0u, 0u, 0u, 0u, 16777248u, 0u, 0u, 0u, 1441792, -196608, 1179648, 1u, 1376256, 131072, 1966080, 1u, 1179648, 262144, 2293760, 1u, {-1, 0}, 0u, 0u, {0u, 0u, 0u, 0u, 0u, 0u}, {seat_game, 0}, 26, 0, 36, 1},
    {"outside_bottom", 305419896u, {seat_gesture, 0}, 6u, 0u, 0, 0, 0, 1u, {seat_units, 0}, {seat_units, 1248}, {seat_units, 312}, {seat_units, 936}, 3, -8, {seat_hot, 0}, 0, 1376256, 393216, 2097152, 786432, -196608, 1179648, 0u, 0u, 0u, 0u, 16777248u, 0u, 0u, 0u, 786432, -196608, 1835008, 1u, 1376256, 131072, 1966080, 1u, 1179648, 262144, 2293760, 1u, {-1, 0}, 0u, 0u, {0u, 0u, 0u, 0u, 0u, 0u}, {seat_game, 0}, 26, 0, 37, 1},
    {"prior_elsewhere", 305419896u, {seat_gesture, 0}, 6u, 0u, 0, 0, 0, 1u, {seat_units, 0}, {seat_units, 1248}, {seat_units, 312}, {seat_units, 936}, 3, -8, {seat_hot, 0}, 0, 1376256, 393216, 2097152, 786432, -196608, 1179648, 0u, 0u, 0u, 0u, 16777248u, 16777248u, 0u, 16777264u, 786432, -196608, 1179648, 1u, 1376256, 131072, 1966080, 1u, 1179648, 262144, 2293760, 1u, {-1, 0}, 0u, 0u, {0u, 0u, 0u, 0u, 0u, 0u}, {seat_game, 0}, 26, 3, 38, 1},
    {"toggle_unselectable", 305419896u, {seat_gesture, 0}, 6u, 0u, 0, 0, 0, 1u, {seat_units, 0}, {seat_units, 1248}, {seat_units, 312}, {seat_units, 936}, 3, -8, {seat_hot, 0}, 0, 1376256, 393216, 2097152, 786432, -196608, 1179648, 4u, 0u, 0u, 0u, 16777232u, 0u, 0u, 0u, 786432, -196608, 1179648, 1u, 1376256, 131072, 1966080, 1u, 1179648, 262144, 2293760, 1u, {-1, 0}, 0u, 0u, {0u, 0u, 0u, 0u, 0u, 0u}, {seat_game, 0}, 29, 1, 39, 2},
    {"other_modifier", 305419896u, {seat_gesture, 0}, 6u, 0u, 0, 0, 0, 1u, {seat_units, 0}, {seat_units, 1248}, {seat_units, 312}, {seat_units, 936}, 3, -8, {seat_hot, 0}, 0, 1376256, 393216, 2097152, 786432, -196608, 1179648, 3u, 0u, 0u, 0u, 16777248u, 16777248u, 0u, 0u, 786432, -196608, 1179648, 1u, 1376256, 131072, 1966080, 1u, 1179648, 262144, 2293760, 1u, {-1, 0}, 0u, 0u, {0u, 0u, 0u, 0u, 0u, 0u}, {seat_game, 0}, 30, 2, 41, 2},
    {"mixed_marks", 305419896u, {seat_gesture, 0}, 6u, 0u, 0, 0, 0, 1u, {seat_units, 0}, {seat_units, 1248}, {seat_units, 312}, {seat_units, 936}, 3, -8, {seat_hot, 0}, 0, 1376256, 393216, 2097152, 786432, -196608, 1179648, 0u, 0u, 0u, 16777408u, 16777248u, 0u, 0u, 192u, 786432, -196608, 1179648, 1u, 1376256, 131072, 1966080, 1u, 1179648, 262144, 2293760, 1u, {-1, 0}, 0u, 0u, {0u, 0u, 0u, 0u, 0u, 0u}, {seat_game, 0}, 32, 2, 43, 2},
    {"endpoints", 305419896u, {seat_gesture, 0}, 6u, 0u, 0, 0, 0, 1u, {seat_units, 0}, {seat_units, 1248}, {seat_units, 0}, {seat_units, 1248}, 3, -8, {seat_hot, 0}, 0, 1376256, 393216, 2097152, 786432, -196608, 1179648, 4u, 0u, 0u, 16777248u, 0u, 0u, 0u, 16777264u, 786432, -196608, 1179648, 1u, 1376256, 131072, 1966080, 1u, 1179648, 262144, 2293760, 1u, {-1, 0}, 0u, 0u, {0u, 0u, 0u, 0u, 0u, 0u}, {seat_game, 0}, 34, 1, 45, 2},
    {"toggle_marked", 305419896u, {seat_gesture, 0}, 6u, 0u, 0, 0, 0, 1u, {seat_units, 0}, {seat_units, 1248}, {seat_units, 312}, {seat_units, 936}, 3, -8, {seat_hot, 0}, 3, 1376256, 393216, 2097152, 786432, -196608, 1179648, 4u, 1u, 1u, 16777408u, 16777248u, 0u, 16777248u, 16777408u, 786432, -196608, 1179648, 1u, 1376256, 131072, 1966080, 1u, 1179648, 262144, 2293760, 1u, {-1, 0}, 0u, 0u, {0u, 2u, 4u, 0u, 0u, 0u}, {seat_game, 0}, 35, 3, 47, 1},
    {"one_visible", 305419896u, {seat_gesture, 0}, 6u, 0u, 0, 0, 0, 1u, {seat_units, 0}, {seat_units, 1248}, {seat_units, 312}, {seat_units, 936}, 3, -8, {seat_hot, 0}, 1, 1376256, 393216, 2097152, 786432, -196608, 1179648, 4u, 0u, 0u, 0u, 16777248u, 0u, 0u, 0u, 786432, -196608, 1179648, 1u, 1376256, 131072, 1966080, 1u, 1179648, 262144, 2293760, 1u, {-1, 0}, 0u, 0u, {1u, 0u, 0u, 0u, 0u, 0u}, {seat_game, 0}, 38, 1, 48, 1},
    {"dead_visible", 305419896u, {seat_gesture, 0}, 6u, 0u, 0, 0, 0, 1u, {seat_units, 0}, {seat_units, 1248}, {seat_units, 312}, {seat_units, 936}, 3, -8, {seat_hot, 0}, 1, 1376256, 393216, 2097152, 786432, -196608, 1179648, 4u, 0u, 0u, 0u, 16777248u, 0u, 0u, 0u, 786432, -196608, 1179648, 1u, 1376256, 131072, 1966080, 1u, 1179648, 262144, 2293760, 1u, {-1, 0}, 0u, 0u, {2u, 0u, 0u, 0u, 0u, 0u}, {seat_game, 0}, 39, 1, 49, 1},
    {"visible_limit", 305419896u, {seat_gesture, 0}, 6u, 0u, 0, 0, 0, 1u, {seat_units, 0}, {seat_units, 936}, {seat_units, 312}, {seat_units, 936}, 3, -8, {seat_hot, 0}, 1, 1376256, 393216, 2097152, 786432, -196608, 1179648, 4u, 0u, 1u, 0u, 16777248u, 0u, 0u, 16777216u, 786432, -196608, 1179648, 1u, 1376256, 131072, 1966080, 1u, 1179648, 262144, 2293760, 1u, {-1, 0}, 0u, 0u, {4u, 0u, 0u, 0u, 0u, 0u}, {seat_game, 0}, 40, 1, 50, 1},
    {"last_in_box", 305419896u, {seat_gesture, 0}, 6u, 0u, 0, 0, 0, 1u, {seat_units, 0}, {seat_units, 1248}, {seat_units, 312}, {seat_units, 936}, 3, -8, {seat_hot, 0}, 0, 1376256, 393216, 2097152, 786432, -196608, 1179648, 0u, 0u, 0u, 0u, 0u, 0u, 16777248u, 0u, 786432, -196608, 1179648, 1u, 1376256, 131072, 1966080, 1u, 786432, 262144, 1441792, 1u, {-1, 0}, 0u, 0u, {0u, 0u, 0u, 0u, 0u, 0u}, {seat_game, 0}, 41, 1, 51, 2},
    {"reverse", 305419896u, {seat_gesture, 0}, 6u, 0u, 0, 0, 0, 1u, {seat_units, 0}, {seat_units, 1248}, {seat_units, 312}, {seat_units, 936}, 3, -8, {seat_hot, 0}, 0, 786432, 0, 1310720, 1376256, 0, 1900544, 0u, 0u, 0u, 0u, 16777248u, 16777248u, 0u, 0u, 786432, -196608, 1179648, 1u, 1376256, 131072, 1966080, 1u, 1179648, 262144, 2293760, 1u, {-1, 0}, 0u, 0u, {0u, 0u, 0u, 0u, 0u, 0u}, {seat_game, 0}, 42, 2, 53, 2},
    {"empty_pool", 305419896u, {seat_gesture, 0}, 6u, 0u, 0, 0, 0, 1u, {seat_units, 312}, {seat_units, 0}, {seat_units, 936}, {seat_units, 624}, 3, -8, {seat_hot, 0}, 0, 1376256, 393216, 2097152, 786432, -196608, 1179648, 4u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 786432, -196608, 1179648, 1u, 1376256, 131072, 1966080, 1u, 1179648, 262144, 2293760, 1u, {-1, 0}, 0u, 0u, {0u, 0u, 0u, 0u, 0u, 0u}, {seat_game, 0}, 44, 0, 55, 1},
    {"negative_count", 305419896u, {seat_gesture, 0}, 6u, 0u, 0, 0, 0, 1u, {seat_units, 0}, {seat_units, 1248}, {seat_units, 312}, {seat_units, 936}, 3, -8, {seat_hot, 0}, -1, 1376256, 393216, 2097152, 786432, -196608, 1179648, 4u, 0u, 0u, 0u, 16777248u, 0u, 0u, 0u, 786432, -196608, 1179648, 1u, 1376256, 131072, 1966080, 1u, 1179648, 262144, 2293760, 1u, {-1, 0}, 0u, 0u, {0u, 0u, 0u, 0u, 0u, 0u}, {seat_game, 0}, 44, 1, 56, 1},
    {"single_pool", 305419896u, {seat_gesture, 0}, 6u, 0u, 0, 0, 0, 1u, {seat_units, 0}, {seat_units, 0}, {seat_units, 0}, {seat_units, 0}, 3, -8, {seat_hot, 0}, 0, 1376256, 393216, 2097152, 786432, -196608, 1179648, 4u, 0u, 0u, 16777409u, 0u, 0u, 0u, 0u, 786432, -196608, 1179648, 1u, 1376256, 131072, 1966080, 1u, 1179648, 262144, 2293760, 1u, {-1, 0}, 0u, 0u, {0u, 0u, 0u, 0u, 0u, 0u}, {seat_game, 0}, 45, 1, 57, 1},
    {"occupied", 305419896u, {seat_gesture, 0}, 6u, 0u, 0, 0, 0, 1u, {seat_units, 0}, {seat_units, 1248}, {seat_units, 312}, {seat_units, 936}, 3, -8, {seat_hot, 0}, 1, 1376256, 393216, 2097152, 786432, -196608, 1179648, 4u, 0u, 0u, 0u, 16777249u, 0u, 0u, 0u, 786432, -196608, 1179648, 1u, 1376256, 131072, 1966080, 1u, 1179648, 262144, 2293760, 1u, {-1, 0}, 0u, 0u, {1u, 0u, 0u, 0u, 0u, 0u}, {seat_game, 0}, 46, 1, 58, 1},
    {"one_kept", 305419896u, {seat_gesture, 0}, 6u, 0u, 0, 0, 0, 1u, {seat_units, 0}, {seat_units, 0}, {seat_units, 0}, {seat_units, 0}, 3, -8, {seat_hot, 0}, 0, 1376256, 393216, 2097152, 786432, -196608, 1179648, 4u, 0u, 0u, 16777457u, 0u, 0u, 0u, 0u, 786432, -196608, 1179648, 1u, 1376256, 131072, 1966080, 1u, 1179648, 262144, 2293760, 1u, {-1, 0}, 0u, 0u, {0u, 0u, 0u, 0u, 0u, 0u}, {seat_game, 0}, 47, 1, 59, 1},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SeatChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr SeatChange seat_changes[] = {
    {seat_game, 95795, 0x40},
    {seat_game, 95795, 0x40},
    {seat_game, 95795, 0x40},
    {seat_units, 616, 0x20},
    {seat_units, 304, 0x20},
    {seat_units, 1552, 0x20},
    {seat_units, 928, 0x20},
    {seat_units, 616, 0x30},
    {seat_units, 928, 0x30},
    {seat_units, 616, 0x30},
    {seat_units, 928, 0x30},
    {seat_units, 1240, 0x20},
    {seat_units, 616, 0x20},
    {seat_units, 928, 0x30},
    {seat_units, 616, 0x20},
    {seat_units, 928, 0x20},
    {seat_units, 1240, 0x20},
    {seat_units, 616, 0x20},
    {seat_units, 928, 0x30},
    {seat_units, 616, 0x30},
    {seat_units, 616, 0x30},
    {seat_units, 616, 0x70},
    {seat_units, 928, 0x30},
    {seat_units, 1240, 0x60},
    {seat_units, 1552, 0x00},
    {seat_units, 616, 0x30},
    {seat_units, 616, 0x30},
    {seat_units, 928, 0x30},
    {seat_units, 1552, 0x20},
    {seat_units, 616, 0x00},
    {seat_units, 616, 0x30},
    {seat_units, 928, 0x30},
    {seat_units, 304, 0x00},
    {seat_units, 616, 0x30},
    {seat_game, 95795, 0x40},
    {seat_units, 304, 0x00},
    {seat_units, 616, 0x30},
    {seat_units, 1552, 0x40},
    {seat_units, 616, 0x70},
    {seat_units, 616, 0x30},
    {seat_units, 616, 0x30},
    {seat_units, 1240, 0x30},
    {seat_units, 616, 0x30},
    {seat_units, 928, 0x30},
    {seat_units, 616, 0x30},
    {seat_units, 304, 0x01},
    {seat_units, 616, 0x71},
    {seat_units, 304, 0x31},
};
enum SeatCalled : uint8_t { seat_calls_allow, seat_calls_issue, seat_calls_reset, seat_calls_show, seat_calls_refresh, seat_calls_sound };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SeatCall {
    SeatCalled called{};
    uint8_t argument_count{};
    SeatRef arguments[7]{};
    SeatRef result{};
};
inline constexpr SeatCall seat_calls[] = {
    {seat_calls_allow, 1, {{seat_units, 1030}}, {-1, 1}},
    {seat_calls_issue, 7, {{seat_gesture, 0}, {seat_units, 1030}, {-1, 305419776}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 1}}, {-1, 0}},
    {seat_calls_allow, 1, {{seat_units, 1030}}, {-1, 1}},
    {seat_calls_issue, 7, {{seat_gesture, 0}, {seat_units, 1030}, {-1, 305419776}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 1}}, {-1, 0}},
    {seat_calls_allow, 1, {{seat_units, 774}}, {-1, 1}},
    {seat_calls_issue, 7, {{seat_gesture, 0}, {seat_units, 774}, {-1, 305419776}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 1}}, {-1, 0}},
    {seat_calls_show, 0, {}, {-1, 0}},
    {seat_calls_show, 0, {}, {-1, 0}},
    {seat_calls_show, 0, {}, {-1, 0}},
    {seat_calls_show, 0, {}, {-1, 0}},
    {seat_calls_refresh, 0, {}, {-1, 0}},
    {seat_calls_sound, 2, {{seat_units, 624}, {-1, 15}}, {-1, 0}},
    {seat_calls_allow, 1, {{seat_units, 1030}}, {-1, 0}},
    {seat_calls_refresh, 0, {}, {-1, 0}},
    {seat_calls_allow, 1, {{seat_units, 1030}}, {-1, 0}},
    {seat_calls_refresh, 0, {}, {-1, 0}},
    {seat_calls_allow, 1, {{seat_units, 1030}}, {-1, 0}},
    {seat_calls_refresh, 0, {}, {-1, 0}},
    {seat_calls_show, 0, {}, {-1, 0}},
    {seat_calls_allow, 1, {{seat_units, 1030}}, {-1, 0}},
    {seat_calls_allow, 1, {{seat_units, 1030}}, {-1, 0}},
    {seat_calls_show, 0, {}, {-1, 0}},
    {seat_calls_refresh, 0, {}, {-1, 0}},
    {seat_calls_show, 0, {}, {-1, 0}},
    {seat_calls_show, 0, {}, {-1, 0}},
    {seat_calls_show, 0, {}, {-1, 0}},
    {seat_calls_refresh, 0, {}, {-1, 0}},
    {seat_calls_sound, 2, {{seat_units, 312}, {-1, 15}}, {-1, 0}},
    {seat_calls_show, 0, {}, {-1, 0}},
    {seat_calls_refresh, 0, {}, {-1, 0}},
    {seat_calls_sound, 2, {{seat_units, 312}, {-1, 15}}, {-1, 0}},
    {seat_calls_refresh, 0, {}, {-1, 0}},
    {seat_calls_refresh, 0, {}, {-1, 0}},
    {seat_calls_sound, 2, {{seat_units, 312}, {-1, 15}}, {-1, 0}},
    {seat_calls_show, 0, {}, {-1, 0}},
    {seat_calls_show, 0, {}, {-1, 0}},
    {seat_calls_show, 0, {}, {-1, 0}},
    {seat_calls_show, 0, {}, {-1, 0}},
    {seat_calls_refresh, 0, {}, {-1, 0}},
    {seat_calls_allow, 1, {{seat_units, 1030}}, {-1, 0}},
    {seat_calls_show, 0, {}, {-1, 0}},
    {seat_calls_refresh, 0, {}, {-1, 0}},
    {seat_calls_sound, 2, {{seat_units, 624}, {-1, 15}}, {-1, 0}},
    {seat_calls_refresh, 0, {}, {-1, 0}},
    {seat_calls_sound, 2, {{seat_units, 312}, {-1, 15}}, {-1, 0}},
    {seat_calls_allow, 1, {{seat_units, 1542}}, {-1, 1}},
    {seat_calls_issue, 7, {{seat_gesture, 0}, {seat_units, 1542}, {-1, 305419776}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 1}}, {-1, 0}},
    {seat_calls_refresh, 0, {}, {-1, 0}},
    {seat_calls_refresh, 0, {}, {-1, 0}},
    {seat_calls_refresh, 0, {}, {-1, 0}},
    {seat_calls_refresh, 0, {}, {-1, 0}},
    {seat_calls_refresh, 0, {}, {-1, 0}},
    {seat_calls_sound, 2, {{seat_units, 936}, {-1, 15}}, {-1, 0}},
    {seat_calls_refresh, 0, {}, {-1, 0}},
    {seat_calls_sound, 2, {{seat_units, 624}, {-1, 15}}, {-1, 0}},
    {seat_calls_show, 0, {}, {-1, 0}},
    {seat_calls_refresh, 0, {}, {-1, 0}},
    {seat_calls_show, 0, {}, {-1, 0}},
    {seat_calls_refresh, 0, {}, {-1, 0}},
    {seat_calls_allow, 1, {{seat_units, 262}}, {-1, 0}},
};
// End of reference cases vmzjvgzght.
// Reference cases, generated: set kghwrxzgtq, 29 cases. Do not edit by hand.
enum BestBuffer : int8_t { best_game, best_target, best_carrier, best_list, best_a, best_b, best_c };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BestRef {
    int8_t buffer{};
    int64_t offset{};
};
struct BestCase {
    const char* name{};
    uint32_t command{};
    uint32_t skip{};
    uint8_t game_local{};
    int32_t game_x{};
    int32_t game_z{};
    int32_t game_y{};
    uint32_t target_flags{};
    uint8_t target_seat{};
    /// Bit pattern.
    uint32_t target_build{};
    uint32_t target_follow{};
    BestRef target_carrier{};
    uint32_t carrier_flags{};
    BestRef list_first{};
    BestRef list_second{};
    BestRef list_third{};
    uint32_t list_length{};
    BestRef match{};
    int32_t result{};
    /// Index into best_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into best_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr BestCase best_cases[] = {
    {"select", 1u, 0u, 3u, 100, -200, 300, 16777248u, 3u, 0x00000000u, 0u, {-1, 0}, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, {best_game, 0}, 15, 0, 0, 0, 3},
    {"other command", 2u, 0u, 3u, 100, -200, 300, 16777248u, 3u, 0x00000000u, 0u, {-1, 0}, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, {best_game, 0}, 19, 0, 0, 3, 3},
    {"zero command", 0u, 0u, 3u, 100, -200, 300, 16777248u, 3u, 0x00000000u, 0u, {-1, 0}, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, {best_game, 0}, 19, 0, 0, 6, 3},
    {"low byte", 257u, 0u, 3u, 100, -200, 300, 16777248u, 3u, 0x00000000u, 0u, {-1, 0}, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, {best_game, 0}, 15, 0, 0, 9, 3},
    {"no hover", 1u, 0u, 3u, 100, -200, 300, 16777248u, 3u, 0x00000000u, 0u, {-1, 0}, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, {best_game, 0}, 19, 0, 0, 12, 3},
    {"skip", 1u, 1u, 3u, 100, -200, 300, 16777248u, 3u, 0x00000000u, 0u, {-1, 0}, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, {best_game, 0}, 19, 0, 0, 15, 2},
    {"wrong seat", 1u, 0u, 3u, 100, -200, 300, 16777248u, 0u, 0x00000000u, 0u, {-1, 0}, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, {best_game, 0}, 19, 0, 0, 17, 3},
    {"held", 1u, 0u, 3u, 100, -200, 300, 16781344u, 3u, 0x00000000u, 0u, {-1, 0}, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, {best_game, 0}, 19, 0, 0, 20, 3},
    {"dead", 1u, 0u, 3u, 100, -200, 300, 32u, 3u, 0x00000000u, 0u, {-1, 0}, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, {best_game, 0}, 19, 0, 0, 23, 3},
    {"no mark", 1u, 0u, 3u, 100, -200, 300, 16777216u, 3u, 0x00000000u, 0u, {-1, 0}, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, {best_game, 0}, 19, 0, 0, 26, 3},
    {"building", 1u, 0u, 3u, 100, -200, 300, 16777248u, 3u, 0x3e000000u, 0u, {-1, 0}, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, {best_game, 0}, 19, 0, 0, 29, 3},
    {"unordered", 1u, 0u, 3u, 100, -200, 300, 16777248u, 3u, 0x7fc00000u, 0u, {-1, 0}, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, {best_game, 0}, 15, 0, 0, 32, 3},
    {"occupied", 1u, 0u, 3u, 100, -200, 300, 16777248u, 3u, 0x00000000u, 1u, {-1, 0}, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, {best_game, 0}, 19, 0, 0, 35, 3},
    {"carrier", 1u, 0u, 3u, 100, -200, 300, 16777248u, 3u, 0x00000000u, 0u, {best_carrier, 0}, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, {best_game, 0}, 19, 0, 0, 38, 3},
    {"airbase", 1u, 0u, 3u, 100, -200, 300, 16777248u, 3u, 0x00000000u, 0u, {best_carrier, 0}, 67108864u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, {best_game, 0}, 15, 0, 0, 41, 3},
    {"self", 1u, 0u, 3u, 100, -200, 300, 16777248u, 3u, 0x00000000u, 0u, {-1, 0}, 0u, {best_target, 0}, {-1, 0}, {-1, 0}, 1u, {best_game, 0}, 15, 0, 0, 44, 3},
    {"swap", 1u, 0u, 3u, 100, -200, 300, 16777248u, 3u, 0x00000000u, 0u, {-1, 0}, 0u, {best_target, 0}, {best_a, 0}, {best_b, 0}, 3u, {best_game, 0}, 7, 0, 1, 47, 5},
    {"middle", 1u, 0u, 3u, 100, -200, 300, 16777248u, 3u, 0x00000000u, 0u, {-1, 0}, 0u, {best_a, 0}, {best_target, 0}, {best_b, 0}, 3u, {best_game, 0}, 7, 1, 1, 52, 5},
    {"single", 1u, 0u, 3u, 100, -200, 300, 16777248u, 3u, 0x00000000u, 0u, {-1, 0}, 0u, {best_a, 0}, {-1, 0}, {-1, 0}, 1u, {best_game, 0}, 19, 2, 0, 57, 4},
    {"three", 1u, 0u, 3u, 100, -200, 300, 16777248u, 3u, 0x00000000u, 0u, {-1, 0}, 0u, {best_a, 0}, {best_b, 0}, {best_c, 0}, 3u, {best_game, 0}, 7, 2, 0, 61, 6},
    {"no point", 1u, 256u, 3u, 100, -200, 300, 16777248u, 3u, 0x00000000u, 0u, {-1, 0}, 0u, {best_b, 0}, {-1, 0}, {-1, 0}, 1u, {best_game, 0}, 11, 2, 0, 67, 3},
    {"occupied but not selectable", 1u, 0u, 3u, 100, -200, 300, 16777217u, 3u, 0x00000000u, 0u, {-1, 0}, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, {best_game, 0}, 19, 2, 0, 70, 3},
    {"below zero", 1u, 0u, 3u, 100, -200, 300, 16777248u, 3u, 0xbe000000u, 0u, {-1, 0}, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, {best_game, 0}, 19, 2, 0, 73, 3},
    {"positive near zero", 1u, 0u, 3u, 100, -200, 300, 16777248u, 3u, 0x38d1b717u, 0u, {-1, 0}, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, {best_game, 0}, 19, 2, 0, 76, 3},
    {"negative near zero", 1u, 0u, 3u, 100, -200, 300, 16777248u, 3u, 0xb8d1b717u, 0u, {-1, 0}, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, {best_game, 0}, 19, 2, 0, 79, 3},
    {"seat above", 1u, 0u, 3u, 100, -200, 300, 16777248u, 4u, 0x00000000u, 0u, {-1, 0}, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, {best_game, 0}, 19, 2, 0, 82, 3},
    {"seat below", 1u, 0u, 3u, 100, -200, 300, 16777248u, 2u, 0x00000000u, 0u, {-1, 0}, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, {best_game, 0}, 19, 2, 0, 85, 3},
    {"least first", 1u, 0u, 3u, 100, -200, 300, 16777248u, 3u, 0x00000000u, 0u, {-1, 0}, 0u, {best_a, 0}, {best_b, 0}, {best_c, 0}, 3u, {best_game, 0}, 1, 2, 0, 88, 6},
    {"hover beyond end", 1u, 0u, 3u, 100, -200, 300, 16777248u, 3u, 0x00000000u, 0u, {-1, 0}, 0u, {best_a, 0}, {best_target, 0}, {-1, 0}, 1u, {best_game, 0}, 19, 2, 0, 94, 4},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct BestChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr BestChange best_changes[] = {
    {best_list, 1, 0x8f},
    {best_list, 5, 0x8f},
};
enum BestCalled : uint8_t { best_calls_hover, best_calls_collect, best_calls_resolve, best_calls_release };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct BestCall {
    BestCalled called{};
    uint8_t argument_count{};
    BestRef arguments[4]{};
    BestRef result{};
};
inline constexpr BestCall best_calls[] = {
    {best_calls_hover, 0, {}, {best_target, 0}},
    {best_calls_collect, 1, {{-2, 0}}, {-1, 0}},
    {best_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {best_calls_hover, 0, {}, {best_target, 0}},
    {best_calls_collect, 1, {{-2, 0}}, {-1, 0}},
    {best_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {best_calls_hover, 0, {}, {best_target, 0}},
    {best_calls_collect, 1, {{-2, 0}}, {-1, 0}},
    {best_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {best_calls_hover, 0, {}, {best_target, 0}},
    {best_calls_collect, 1, {{-2, 0}}, {-1, 0}},
    {best_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {best_calls_hover, 0, {}, {-1, 0}},
    {best_calls_collect, 1, {{-2, 0}}, {-1, 0}},
    {best_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {best_calls_collect, 1, {{-2, 0}}, {-1, 0}},
    {best_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {best_calls_hover, 0, {}, {best_target, 0}},
    {best_calls_collect, 1, {{-2, 0}}, {-1, 0}},
    {best_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {best_calls_hover, 0, {}, {best_target, 0}},
    {best_calls_collect, 1, {{-2, 0}}, {-1, 0}},
    {best_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {best_calls_hover, 0, {}, {best_target, 0}},
    {best_calls_collect, 1, {{-2, 0}}, {-1, 0}},
    {best_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {best_calls_hover, 0, {}, {best_target, 0}},
    {best_calls_collect, 1, {{-2, 0}}, {-1, 0}},
    {best_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {best_calls_hover, 0, {}, {best_target, 0}},
    {best_calls_collect, 1, {{-2, 0}}, {-1, 0}},
    {best_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {best_calls_hover, 0, {}, {best_target, 0}},
    {best_calls_collect, 1, {{-2, 0}}, {-1, 0}},
    {best_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {best_calls_hover, 0, {}, {best_target, 0}},
    {best_calls_collect, 1, {{-2, 0}}, {-1, 0}},
    {best_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {best_calls_hover, 0, {}, {best_target, 0}},
    {best_calls_collect, 1, {{-2, 0}}, {-1, 0}},
    {best_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {best_calls_hover, 0, {}, {best_target, 0}},
    {best_calls_collect, 1, {{-2, 0}}, {-1, 0}},
    {best_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {best_calls_hover, 0, {}, {best_target, 0}},
    {best_calls_collect, 1, {{-2, 0}}, {-1, 0}},
    {best_calls_release, 1, {{best_list, 0}}, {-1, 0}},
    {best_calls_hover, 0, {}, {best_target, 0}},
    {best_calls_collect, 1, {{-2, 0}}, {-1, 0}},
    {best_calls_resolve, 4, {{-1, 1}, {best_b, 0}, {best_target, 0}, {best_game, 95764}}, {-1, 14}},
    {best_calls_resolve, 4, {{-1, 1}, {best_a, 0}, {best_target, 0}, {best_game, 95764}}, {-1, 7}},
    {best_calls_release, 1, {{best_list, 0}}, {-1, 0}},
    {best_calls_hover, 0, {}, {best_target, 0}},
    {best_calls_collect, 1, {{-2, 0}}, {-1, 0}},
    {best_calls_resolve, 4, {{-1, 1}, {best_a, 0}, {best_target, 0}, {best_game, 95764}}, {-1, 7}},
    {best_calls_resolve, 4, {{-1, 1}, {best_b, 0}, {best_target, 0}, {best_game, 95764}}, {-1, 14}},
    {best_calls_release, 1, {{best_list, 0}}, {-1, 0}},
    {best_calls_hover, 0, {}, {best_target, 0}},
    {best_calls_collect, 1, {{-2, 0}}, {-1, 0}},
    {best_calls_resolve, 4, {{-1, 1}, {best_a, 0}, {best_target, 0}, {best_game, 95764}}, {-1, 19}},
    {best_calls_release, 1, {{best_list, 0}}, {-1, 0}},
    {best_calls_hover, 0, {}, {best_target, 0}},
    {best_calls_collect, 1, {{-2, 0}}, {-1, 0}},
    {best_calls_resolve, 4, {{-1, 1}, {best_a, 0}, {best_target, 0}, {best_game, 95764}}, {-1, 14}},
    {best_calls_resolve, 4, {{-1, 1}, {best_b, 0}, {best_target, 0}, {best_game, 95764}}, {-1, 7}},
    {best_calls_resolve, 4, {{-1, 1}, {best_c, 0}, {best_target, 0}, {best_game, 95764}}, {-1, 19}},
    {best_calls_release, 1, {{best_list, 0}}, {-1, 0}},
    {best_calls_collect, 1, {{-2, 0}}, {-1, 0}},
    {best_calls_resolve, 4, {{-1, 1}, {best_b, 0}, {-1, 0}, {-1, 0}}, {-1, 11}},
    {best_calls_release, 1, {{best_list, 0}}, {-1, 0}},
    {best_calls_hover, 0, {}, {best_target, 0}},
    {best_calls_collect, 1, {{-2, 0}}, {-1, 0}},
    {best_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {best_calls_hover, 0, {}, {best_target, 0}},
    {best_calls_collect, 1, {{-2, 0}}, {-1, 0}},
    {best_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {best_calls_hover, 0, {}, {best_target, 0}},
    {best_calls_collect, 1, {{-2, 0}}, {-1, 0}},
    {best_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {best_calls_hover, 0, {}, {best_target, 0}},
    {best_calls_collect, 1, {{-2, 0}}, {-1, 0}},
    {best_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {best_calls_hover, 0, {}, {best_target, 0}},
    {best_calls_collect, 1, {{-2, 0}}, {-1, 0}},
    {best_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {best_calls_hover, 0, {}, {best_target, 0}},
    {best_calls_collect, 1, {{-2, 0}}, {-1, 0}},
    {best_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {best_calls_hover, 0, {}, {best_target, 0}},
    {best_calls_collect, 1, {{-2, 0}}, {-1, 0}},
    {best_calls_resolve, 4, {{-1, 1}, {best_a, 0}, {best_target, 0}, {best_game, 95764}}, {-1, 1}},
    {best_calls_resolve, 4, {{-1, 1}, {best_b, 0}, {best_target, 0}, {best_game, 95764}}, {-1, 14}},
    {best_calls_resolve, 4, {{-1, 1}, {best_c, 0}, {best_target, 0}, {best_game, 95764}}, {-1, 19}},
    {best_calls_release, 1, {{best_list, 0}}, {-1, 0}},
    {best_calls_hover, 0, {}, {best_target, 0}},
    {best_calls_collect, 1, {{-2, 0}}, {-1, 0}},
    {best_calls_resolve, 4, {{-1, 1}, {best_a, 0}, {best_target, 0}, {best_game, 95764}}, {-1, 19}},
    {best_calls_release, 1, {{best_list, 0}}, {-1, 0}},
};
// End of reference cases kghwrxzgtq.
// clang-format on

template <class Record, class Case, class Change>
void check_changes(
    const Record& after, Record before, const Case& c, const Change* changes, int buffer
) {
    auto* data = reinterpret_cast<uint8_t*>(&before);
    for (uint32_t i = 0; i < c.change_count; ++i) {
        const auto& change = changes[c.first_change + i];
        OA_CHECK(change.buffer == buffer);
        OA_CHECK(change.offset < sizeof(before));
        if (change.offset < sizeof(before))
            data[change.offset] = change.value;
    }
    OA_CHECK(std::memcmp(&after, &before, sizeof(before)) == 0);
}

void test_rebinding() {
    for (const auto& c : rebind_cases) {
        struct Chain {
            UnitCallbackNode node{};
            KingdomsUnit unit{};
            uint32_t next{};
        } chain;

        chain.unit.flags = c.unit_flags;
        chain.next = c.first_call;
        RebindHooks hooks{};
        hooks.context = &chain;
        hooks.detach = [](void* context, UnitCallbackNode& node) {
            auto& state = *static_cast<Chain*>(context);
            const auto& call = rebind_calls[state.next++];
            OA_CHECK(call.called == rebind_calls_detach);
            OA_CHECK(call.arguments[0].buffer == rebind_node && &state.node == &node);
        };
        hooks.attach = [](void* context, UnitCallbackNode& node, KingdomsUnit* target) {
            auto& state = *static_cast<Chain*>(context);
            const auto& call = rebind_calls[state.next++];
            OA_CHECK(call.called == rebind_calls_attach);
            OA_CHECK(call.arguments[0].buffer == rebind_node && &state.node == &node);
            OA_CHECK(target == (call.arguments[1].buffer == rebind_unit ? &state.unit : nullptr));
        };
        sim_rebind_if_alive(
            chain.node, c.target.buffer == rebind_unit ? &chain.unit : nullptr, hooks
        );
        OA_CHECK(chain.next == c.first_call + c.call_count);
    }
}

void test_pair() {
    for (const auto& c : pair_cases) {
        KingdomsUnit actor{}, target{};
        KingdomsUnitDef definitions[4]{};
        actor.def = pair_first;
        target.def = pair_second;
        definitions[actor.def].capability_flags = c.first_bits;
        definitions[target.def].capability_flags = c.second_bits;
        target.flags = c.target_flags;
        OA_CHECK(sim_can_reclaim_target(actor, target, definitions) == c.result);
    }
}

void test_visits() {
    for (const auto& c : visit_cases) {
        KingdomsUnit units[4]{};
        auto& actor = units[visit_actor];
        auto& target = units[visit_target];
        actor.seat = visit_owner;
        actor.type_index = c.actor_kind;
        actor.pos_x = c.actor_x;
        actor.pos_z = c.actor_z;
        actor.flags = c.actor_flags;
        target.seat = visit_other;
        target.type_index = c.target_kind;
        target.pos_x = c.target_x;
        target.pos_z = c.target_z;
        target.flags = c.target_flags;
        target.build_remaining = std::bit_cast<float>(c.target_build);
        KingdomsPlayer seats[6]{};
        seats[visit_owner].allied[3] = c.owner_allied;
        seats[visit_other].index = c.other_index;
        AreaRepair rules[2]{};
        rules[visit_rules] = {
            0,
            std::bit_cast<float>(c.rules_scale),
            c.rules_radius,
            std::bit_cast<float>(c.rules_base),
            c.rules_enemy,
            c.rules_factor
        };
        RepairVisit state{0, visit_actor, visit_rules, c.visit_apply, c.visit_count};
        const auto before = state;
        OrderCommandWorld world{};
        world.tables.units = units;
        world.tables.unit_count = 4;
        world.players = seats;
        world.player_count = 6;

        struct Repair {
            KingdomsUnit* units;
            uint32_t next;
            uint32_t end;
        } repair{units, c.first_call, c.first_call + c.call_count};

        RepairVisitHooks hooks{&repair, rules};
        hooks.repair = [](void* context,
                          KingdomsUnit& from,
                          KingdomsUnit& to,
                          float amount,
                          uint8_t charge) -> int32_t {
            auto& log = *static_cast<Repair*>(context);
            OA_CHECK(log.next < log.end);
            if (log.next >= log.end)
                return 0;
            const auto& call = visit_calls[log.next++];
            OA_CHECK(call.called == visit_calls_repair);
            OA_CHECK(&from == &log.units[call.arguments[0].buffer]);
            OA_CHECK(&to == &log.units[call.arguments[1].buffer]);
            OA_CHECK(std::bit_cast<uint32_t>(amount) == call.arguments[2].offset);
            OA_CHECK(charge == call.arguments[3].offset);
            return static_cast<int32_t>(call.result.offset);
        };
        sim_visit_repair_target(state, target, world, hooks);
        OA_CHECK(repair.next == repair.end);
        check_changes(state, before, c, visit_changes, visit_visit);
    }
}

template <class Ref>
oa_ref32 slot(Ref value) {
    return value.buffer < 0 ? 0u : static_cast<oa_ref32>(value.buffer);
}

template <class Case>
void check_damage(const Case& c) {
    KingdomsWeapon weapon{};
    weapon.damage = slot(c.weapon_tree);
    weapon.damage_default = c.weapon_fallback;
    KingdomsDamageHeader headers[2]{};
    headers[1].head = slot(c.table_head);
    headers[1].nil = slot(c.table_nil);
    KingdomsDamageNode nodes[7]{};
    nodes[2].parent = slot(c.head_parent);
    nodes[3].hash = c.root_key;
    nodes[3].damage = c.root_amount;
    nodes[3].left = slot(c.root_left);
    nodes[3].right = slot(c.root_right);
    nodes[4].hash = c.left_key;
    nodes[4].damage = c.left_amount;
    nodes[4].left = slot(c.left_left);
    nodes[4].right = slot(c.left_right);
    nodes[5].hash = c.right_key;
    nodes[5].damage = c.right_amount;
    nodes[5].left = slot(c.right_left);
    nodes[5].right = slot(c.right_right);
    const DamageTables tables{headers, nodes};
    if constexpr (requires { c.unit_definition; }) {
        KingdomsUnitDef definitions[2]{};
        definitions[0].damage_category = c.first_category;
        definitions[1].damage_category = c.second_category;
        KingdomsUnit unit{};
        unit.def = c.unit_definition.buffer == category_first ? 0u : 1u;
        const auto* target = c.target.buffer == category_unit ? &unit : nullptr;
        OA_CHECK(sim_lookup_unit_damage(weapon, target, definitions, tables) == c.result);
    } else if constexpr (requires { c.target; }) {
        KingdomsUnit unit{};
        unit.def = c.unit_key;
        OA_CHECK(
            sim_lookup_def_word(weapon, c.target.buffer == lookup_unit ? &unit : nullptr, tables) ==
            c.result
        );
    } else {
        OA_CHECK(sim_map_lookup_or_word(weapon, c.key, tables) == c.result);
    }
}

// The test supplies the three command operations at link time. They check the
// order and arguments of the calls and give the answer for the current case.
template <class Call>
struct Calls {
    std::span<const Call> remaining{};

    template <class Case>
    void start(const Case& c, std::span<const Call> all) {
        remaining = all.subspan(c.first_call, c.call_count);
    }

    Call take(decltype(Call::called) kind) {
        OA_CHECK(!remaining.empty());
        if (remaining.empty())
            return {};
        auto call = remaining.front();
        remaining = remaining.subspan(1);
        OA_CHECK(call.called == kind);
        return call;
    }
};

Calls<SeatCall> seat;
Calls<ChooseCall> choose;
Calls<DispatchCall> dispatch;
Calls<StoredCall> stored;
Calls<BestCall> best;
Calls<LatchCall> latch;
KingdomsUnit selection[7]{};
OrderGesture input{};
KingdomsGame game{};
OrderCommandWorld world{};
OrderCommandHooks commands{};
IssueOrderHooks issue_hooks{};
DispatchHooks desktop{};
UnitList collected{}, local_units{};
uint32_t random_state{}, seed{};
sim::core::walk::WalkHooks walk{};

std::array<KingdomsUnit, 5> pool{};
std::array<KingdomsUnitDef, 5> types{};
OrderSoundHooks sounds{};
int clears{};
constexpr oa_ref32 pool_base = 4096;

int32_t clear(KingdomsGame& match, const sim::core::walk::WalkHooks& hooks) {
    OA_CHECK(&match == &game && &hooks == &walk);
    if (!dispatch.remaining.empty())
        return static_cast<int32_t>(dispatch.take(dispatch_calls_clear).result.offset);
    // The core clears live units across the whole pool, including other seats.
    constexpr uint32_t alive = 0x01000000u;
    constexpr uint32_t selected = 0x10u;
    constexpr uint32_t keep = 0xffffff2fu;
    if (game.unit_array_begin > game.unit_array_end)
        return 0;
    int32_t prior = 0;
    for (auto& unit : std::span(pool).first(
             (game.unit_array_end - game.unit_array_begin) / sizeof(KingdomsUnit) + 1
         )) {
        if ((unit.flags & alive) == 0)
            continue;
        if ((unit.flags & selected) != 0)
            ++prior;
        unit.flags &= keep;
    }
    if (!choose.remaining.empty() && ++clears == 2) {
        const auto call = choose.take(choose_calls_drag);
        OA_CHECK(call.arguments[0].buffer == choose_gesture && call.result.offset == 0);
        OA_CHECK(choose.take(choose_calls_clear).result.offset == prior);
    }
    return prior;
}

DispatchEnv env{
    game,
    world,
    commands,
    issue_hooks,
    desktop,
    collected,
    local_units,
    random_state,
    seed,
    walk,
    clear
};

template <class Call>
void check_issue(
    const Call& call,
    const OrderGesture& gesture,
    uint32_t command,
    uint32_t script,
    const int32_t* point,
    int32_t a,
    int32_t b,
    int32_t d
) {
    const auto& args = call.arguments;
    OA_CHECK(call.argument_count == 7);
    OA_CHECK(&gesture == &input && args[0].buffer == 1);
    // The mode argument is a byte. Its unused high bytes may belong to the match reference.
    OA_CHECK(command == static_cast<uint8_t>(args[1].offset));
    OA_CHECK(script == args[2].offset);
    OA_CHECK((point != nullptr) == (args[3].buffer == 0));
    if (point) {
        OA_CHECK(args[3].offset == offsetof(KingdomsGame, point_x));
        OA_CHECK(point[0] == game.point_x && point[1] == game.point_z && point[2] == game.point_y);
    }
    OA_CHECK(a == args[4].offset && b == args[5].offset && d == args[6].offset);
}

} // namespace

namespace oa::kingdoms::sim::orders {

int32_t order_command_allowed_without_target(
    uint32_t command,
    const KingdomsGame& match,
    const OrderCommandWorld& view,
    const OrderCommandHooks& hooks
) noexcept {
    OA_CHECK(&match == &game && &view == &world && &hooks == &commands);
    if (!seat.remaining.empty()) {
        const auto call = seat.take(seat_calls_allow);
        OA_CHECK(command == static_cast<uint8_t>(call.arguments[0].offset));
        return static_cast<int32_t>(call.result.offset);
    }
    const auto call = choose.take(choose_calls_allow);
    OA_CHECK(command == static_cast<uint8_t>(call.arguments[0].offset));
    return static_cast<int32_t>(call.result.offset);
}

void sim_issue_build_or_move(
    KingdomsGame& match,
    const IssueTables& tables,
    const OrderGesture& gesture,
    uint32_t command,
    uint32_t script,
    int32_t* point,
    int32_t a,
    int32_t b,
    int32_t d,
    UnitList& drag,
    UnitList& local,
    uint32_t& state,
    uint32_t& crt,
    const IssueOrderHooks& hooks
) {
    OA_CHECK(&match == &game && &tables == &world.tables && &hooks == &issue_hooks);
    OA_CHECK(&drag == &collected && &local == &local_units);
    OA_CHECK(&state == &random_state && &crt == &seed);
    if (!seat.remaining.empty())
        check_issue(seat.take(seat_calls_issue), gesture, command, script, point, a, b, d);
    else if (!choose.remaining.empty())
        check_issue(choose.take(choose_calls_issue), gesture, command, script, point, a, b, d);
    else if (!dispatch.remaining.empty())
        check_issue(dispatch.take(dispatch_calls_issue), gesture, command, script, point, a, b, d);
    else
        check_issue(stored.take(stored_calls_issue), gesture, command, script, point, a, b, d);
}

int32_t sim_resolve_order_command(
    uint32_t command,
    const KingdomsUnit& unit,
    const KingdomsUnit* target,
    const OrderPoint* point,
    const KingdomsGame& match,
    const OrderCommandWorld& view,
    const OrderCommandHooks& hooks
) noexcept {
    OA_CHECK(&match == &game && &view == &world && &hooks == &commands);
    const auto call = best.take(best_calls_resolve);
    const auto& args = call.arguments;
    OA_CHECK(command == args[0].offset);
    OA_CHECK(&unit == &selection[args[1].buffer]);
    OA_CHECK(target == (args[2].buffer == best_target ? &selection[best_target] : nullptr));
    OA_CHECK((point != nullptr) == (args[3].buffer == best_game));
    if (point) {
        OA_CHECK(args[3].offset == offsetof(KingdomsGame, point_x));
        OA_CHECK(point->x == game.point_x && point->y == game.point_z && point->z == game.point_y);
    }
    return static_cast<int32_t>(call.result.offset);
}

} // namespace oa::kingdoms::sim::orders

namespace {

void reset(void*, KingdomsGame& match) {
    OA_CHECK(&match == &game);
    if (!choose.remaining.empty())
        choose.take(choose_calls_reset);
    else if (!dispatch.remaining.empty())
        dispatch.take(dispatch_calls_reset);
    else
        latch.take(latch_calls_reset);
    match.order_mode = 1;
    match.command_flags &= ~64u;
}

void test_best() {
    issue_hooks.hover_unit = [](void*, KingdomsGame& match) -> KingdomsUnit* {
        OA_CHECK(&match == &game);
        const auto call = best.take(best_calls_hover);
        return call.result.buffer == best_target ? &selection[best_target] : nullptr;
    };
    uint32_t length{};
    desktop.context = &length;
    desktop.collect = [](void* context, UnitList& list) {
        const auto call = best.take(best_calls_collect);
        OA_CHECK(call.arguments[0].buffer == -2);
        OA_CHECK(list.count == 0 && list.capacity == 3);
        list.count = static_cast<int32_t>(*static_cast<const uint32_t*>(context));
    };
    world.tables.units = selection;
    world.tables.unit_count = 7;
    // A carrier link holds the carrier's place in the match's unit array.
    constexpr oa_ref32 selection_base = 8192;
    const auto saved_begin = game.unit_array_begin;
    const auto saved_end = game.unit_array_end;
    game.unit_array_begin = selection_base;
    game.unit_array_end = selection_base + 6 * sizeof(KingdomsUnit);
    for (const auto& c : best_cases) {
        best.start(c, best_calls);
        game.local_seat = c.game_local;
        game.point_x = c.game_x;
        game.point_z = c.game_z;
        game.point_y = c.game_y;
        auto& target = selection[best_target];
        target.flags = c.target_flags;
        target.seat_byte = c.target_seat;
        target.build_remaining = std::bit_cast<float>(c.target_build);
        target.occupy_follow = c.target_follow;
        target.carrier = c.target_carrier.buffer < 0
                             ? 0u
                             : selection_base + static_cast<oa_ref32>(c.target_carrier.buffer) *
                                                    sizeof(KingdomsUnit);
        selection[best_carrier].flags = c.carrier_flags;
        BestRef refs[]{c.list_first, c.list_second, c.list_third};
        length = c.list_length;
        KingdomsUnit* list[3]{};
        for (size_t i = 0; i < 3; ++i)
            if (refs[i].buffer >= 0)
                list[i] = &selection[refs[i].buffer];
        OA_CHECK(
            sim_best_order_command(c.command, static_cast<int32_t>(c.skip), {list, 0, 3}, env) ==
            c.result
        );
        // The scratch list is caller-owned. Its release marks the end of the walk.
        const auto release = best.take(best_calls_release);
        OA_CHECK(
            release.arguments[0].buffer == (refs[0].buffer < 0 ? -1 : static_cast<int>(best_list))
        );
        OA_CHECK(best.remaining.empty());
        // The four unit buffers differ in byte one of their list entries.
        constexpr uint32_t tokens[]{0, 0x8800, 0, 0, 0x8d00, 0x8f00, 0x9100};
        std::array<uint32_t, 3> before{}, after{};
        for (size_t i = 0; i < 3; ++i) {
            before[i] = tokens[slot(refs[i])];
            if (list[i])
                after[i] = tokens[list[i] - selection];
        }
        check_changes(after, before, c, best_changes, best_list);
    }
    game.unit_array_begin = saved_begin;
    game.unit_array_end = saved_end;
    desktop.context = nullptr;
}

template <class Case>
void prepare(const Case& c) {
    game.order_mode = c.game_mode;
    game.command_flags = c.game_flags;
    game.point_x = c.game_x;
    game.point_z = c.game_z;
    game.point_y = c.game_y;
    input.flags = c.gesture_flags;
    if constexpr (requires { c.settings_plain; })
        world.plain_command_byte = c.settings_plain;
}

void initialize_pool() {
    game = {};
    pool = {};
    world = {};
    game.unit_array_begin = pool_base;
    game.unit_array_end = pool_base + 4 * sizeof(KingdomsUnit);
    game.players[0].units_begin = game.unit_array_begin;
    game.players[0].units_end = game.unit_array_end;
    world.tables.units = pool.data();
    world.tables.unit_count = static_cast<uint32_t>(pool.size());
    world.tables.definitions = types.data();
    world.tables.definition_count = static_cast<uint32_t>(types.size());
    issue_hooks.envs.sound_hooks = &sounds;
    issue_hooks.envs.sound_override = -1;
    issue_hooks.envs.sound_voice = 1;
    sounds.context = nullptr;
    sounds.play_named_sound = [](void* context,
                                 int32_t id,
                                 const char* cue,
                                 int32_t mode,
                                 int32_t volume) {
        OA_CHECK(std::strcmp(cue, "select") == 0 && mode == 7 && volume == 127);
        if (context == &seat) {
            const auto call = seat.take(seat_calls_sound);
            OA_CHECK(call.arguments[0].buffer == seat_units);
            OA_CHECK(call.arguments[0].offset == id * static_cast<int32_t>(sizeof(KingdomsUnit)));
            OA_CHECK(call.arguments[1].offset == 15);
        } else {
            OA_CHECK(id == 0);
        }
    };
}

void test_seats() {
    for (const auto& c : seat_cases) {
        initialize_pool();
        seat.start(c, seat_calls);
        sounds.context = &seat;
        prepare(c);
        game.local_seat = c.game_seat;
        game.unit_array_begin = pool_base + static_cast<uint32_t>(c.game_pool.offset);
        game.unit_array_end = pool_base + static_cast<uint32_t>(c.game_end.offset);
        auto& player = game.players[game.local_seat];
        player.units_begin = pool_base + static_cast<uint32_t>(c.game_begin.offset);
        player.units_end = pool_base + static_cast<uint32_t>(c.game_last.offset);
        game.view_x = c.game_view_x;
        game.view_y = c.game_view_y;
        game.hot_ids = slot(c.game_hot);
        game.hot_index = c.game_count;
        world.tables.hot_ids = c.game_count > 0 ? c.hot_ids : nullptr;
        world.tables.hot_capacity = std::size(c.hot_ids);
        game.drag_x0 = c.game_x0;
        game.drag_z0 = c.game_z0;
        game.drag_y0 = c.game_y0;
        game.drag_x1 = c.game_x1;
        game.drag_z1 = c.game_z1;
        game.drag_y1 = c.game_y1;
        pool[0].seat_byte = c.units_seat0;
        pool[4].seat_byte = c.units_seat4;
        pool[0].flags = c.units_flags0;
        pool[1].flags = c.units_flags1;
        pool[2].flags = c.units_flags2;
        pool[3].flags = c.units_flags3;
        pool[4].flags = c.units_flags4;
        pool[1].pos_x = c.units_x1;
        pool[1].pos_y = c.units_y1;
        pool[1].pos_z = c.units_z1;
        pool[1].seat_byte = c.units_seat1;
        pool[2].pos_x = c.units_x2;
        pool[2].pos_y = c.units_y2;
        pool[2].pos_z = c.units_z2;
        pool[2].seat_byte = c.units_seat2;
        pool[3].pos_x = c.units_x3;
        pool[3].pos_y = c.units_y3;
        pool[3].pos_z = c.units_z3;
        pool[3].seat_byte = c.units_seat3;
        pool[1].carrier = c.units_carrier.buffer < 0
                              ? 0u
                              : pool_base + static_cast<uint32_t>(c.units_carrier.offset);
        pool[1].occupy_follow = c.units_follow;
        pool[1].build_remaining = std::bit_cast<float>(c.units_remaining);
        for (uint32_t i = 0; i < pool.size(); ++i) {
            pool[i].def = i;
            types[i].sound_class = static_cast<int32_t>(i);
        }
        auto expected_game = game;
        auto expected_units = pool;
        for (uint32_t i = c.first_change; i < c.first_change + c.change_count; ++i) {
            const auto change = seat_changes[i];
            if (change.buffer == seat_game) {
                OA_CHECK(change.offset < sizeof(expected_game));
                if (change.offset < sizeof(expected_game))
                    reinterpret_cast<uint8_t*>(&expected_game)[change.offset] = change.value;
            } else {
                OA_CHECK(change.buffer == seat_units && change.offset < sizeof(expected_units));
                if (change.offset < sizeof(expected_units))
                    reinterpret_cast<uint8_t*>(&expected_units)[change.offset] = change.value;
            }
        }
        sim_issue_or_select(input, c.scratch, env);
        OA_CHECK(std::memcmp(&game, &expected_game, sizeof(game)) == 0);
        OA_CHECK(std::memcmp(&pool, &expected_units, sizeof(pool)) == 0);
        OA_CHECK(seat.remaining.empty());
    }
}

void test_clicks() {
    desktop.reset = reset;
    desktop.refresh_selection = [](void*) {
        if (!choose.remaining.empty()) {
            const auto call = choose.take(choose_calls_drag);
            OA_CHECK(call.arguments[0].buffer == choose_gesture);
            OA_CHECK(call.result.offset == 1);
        } else {
            seat.take(seat_calls_refresh);
        }
    };
    desktop.cursor = [](void*) {
        return static_cast<int32_t>(dispatch.take(dispatch_calls_cursor).result.offset);
    };
    desktop.toggle = [](void*, const OrderGesture& gesture) {
        const auto call = dispatch.take(dispatch_calls_toggle);
        OA_CHECK(&gesture == &input && call.arguments[0].buffer == dispatch_gesture);
    };
    desktop.show_desktop = [](void*) {
        if (!choose.remaining.empty()) {
            choose.take(choose_calls_show);
        } else if (!dispatch.remaining.empty()) {
            dispatch.take(dispatch_calls_show);
        } else {
            seat.take(seat_calls_show);
        }
    };
    for (const auto& c : latch_cases) {
        latch.start(c, latch_calls);
        game.command_flags = c.game_flags;
        game.order_mode = c.game_mode;
        const auto before = game;
        sim_latch_command_bit(game, c.keep, desktop);
        check_changes(game, before, c, latch_changes, latch_game);
        OA_CHECK(latch.remaining.empty());
    }
    // The box is a point at the origin. A previously selected unit stands
    // outside it so that a toggle can preserve that selection.
    initialize_pool();
    for (const auto& c : choose_cases) {
        choose.start(c, choose_calls);
        clears = 0;
        prepare(c);
        pool = {};
        const auto name = std::string_view(c.name);
        if (name == "select" || name == "drag")
            pool[1].flags = 0x01000020;
        if (name != "none" && name != "select") {
            pool[2].flags = 0x01000030;
            pool[2].pos_x = 65536;
        }
        if (name == "reset")
            pool[3].flags = 0x01000030;
        OA_CHECK(
            seat_selection::selected_count(game, world.tables) ==
            choose.take(choose_calls_count).result.offset
        );
        const auto before = game;
        sim_issue_or_select(input, c.scratch, env);
        check_changes(game, before, c, choose_changes, choose_game);
        OA_CHECK(choose.remaining.empty());
    }
    for (const auto& c : dispatch_cases) {
        dispatch.start(c, dispatch_calls);
        prepare(c);
        const auto before = game;
        sim_dispatch_order_command(input, c.scratch, env);
        check_changes(game, before, c, dispatch_changes, dispatch_game);
        OA_CHECK(dispatch.remaining.empty());
    }
    for (const auto& c : stored_cases) {
        stored.start(c, stored_calls);
        prepare(c);
        const auto before = game;
        sim_issue_stored_order(input, c.ecx, env);
        OA_CHECK(std::memcmp(&game, &before, sizeof(game)) == 0);
        OA_CHECK(stored.remaining.empty());
    }
}

#ifndef _WIN32
// Malformed engine tables and missing operations must stop the walk.
void expect_abort(void (*run)()) {
    const pid_t child = fork();
    OA_CHECK(child >= 0);
    if (child < 0)
        return;
    if (child == 0) {
        run();
        _exit(0);
    }
    int status{};
    OA_CHECK(waitpid(child, &status, 0) == child);
    OA_CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
}

void test_invalid_bindings() {
    expect_abort([] {
        KingdomsUnit actor{}, target{};
        KingdomsUnitDef defs[2]{};
        actor.def = 1;
        (void)sim_can_reclaim_target(actor, target, std::span(defs, 1));
    });
    expect_abort([] {
        KingdomsUnit units[2]{};
        units[0].flags = 1;
        units[1].type_index = 1;
        units[1].seat = 1;
        units[1].flags = 0x1000000;
        KingdomsPlayer players[2]{};
        players[1].index = 11;
        OrderCommandWorld view{};
        view.tables.units = units;
        view.tables.unit_count = 2;
        view.players = players;
        view.player_count = 2;
        AreaRepair rules[1]{};
        RepairVisit state{};
        sim_visit_repair_target(state, units[1], view, {nullptr, rules});
    });
    expect_abort([] {
        desktop.collect = [](void*, UnitList& list) { list.count = -1; };
        (void)sim_best_order_command(1, 1, {}, env);
    });
    expect_abort([] {
        desktop.collect = [](void*, UnitList& list) { list.count = 1; };
        KingdomsUnit* spare[1]{&selection[best_a]};
        (void)sim_best_order_command(1, 1, {spare, 0, 0}, env);
    });
    expect_abort([] { sim_latch_command_bit(game, 0, {}); });
    expect_abort([] {
        initialize_pool();
        game.local_seat = 11;
        (void)seat_selection::local_window(game);
    });
    expect_abort([] {
        initialize_pool();
        game.unit_array_begin = 0;
        (void)seat_selection::unit_at(game, world.tables, 0);
    });
    expect_abort([] {
        initialize_pool();
        (void)seat_selection::unit_at(game, world.tables, pool_base - 312);
    });
    expect_abort([] {
        initialize_pool();
        (void)seat_selection::unit_at(game, world.tables, pool_base + 1);
    });
    expect_abort([] {
        initialize_pool();
        game.unit_array_end = pool_base + 3 * 312;
        (void)seat_selection::unit_at(game, world.tables, pool_base + 4 * 312);
    });
    expect_abort([] {
        initialize_pool();
        world.tables.unit_count = 4;
        (void)seat_selection::unit_at(game, world.tables, pool_base + 4 * 312);
    });
    expect_abort([] {
        initialize_pool();
        world.tables.units = nullptr;
        (void)seat_selection::unit_at(game, world.tables, pool_base);
    });
    expect_abort([] {
        initialize_pool();
        desktop.show_desktop = [](void*) {};
        game.hot_index = 1;
        world.tables.hot_capacity = 1;
        sim_issue_or_select(input, 0, env);
    });
    expect_abort([] {
        initialize_pool();
        desktop.show_desktop = [](void*) {};
        uint16_t ids[1]{};
        world.tables.hot_ids = ids;
        game.hot_index = 1;
        sim_issue_or_select(input, 0, env);
    });
    expect_abort([] {
        initialize_pool();
        pool[0].flags = 0x01000020;
        sim_issue_or_select(input, 0, env);
    });
    expect_abort([] {
        initialize_pool();
        desktop.refresh_selection = [](void*) {};
        issue_hooks.envs.sound_hooks = nullptr;
        pool[0].flags = 0x01000020;
        sim_issue_or_select(input, 0, env);
    });
}
#endif

} // namespace

int main() {
#ifndef _WIN32
    test_invalid_bindings();
#endif
    test_rebinding();
    test_pair();
    test_visits();
    for (const auto& c : damage_cases)
        check_damage(c);
    for (const auto& c : lookup_cases)
        check_damage(c);
    for (const auto& c : category_cases)
        check_damage(c);
    test_best();
    test_clicks();
    test_seats();
    return oa::test::check_exit_status();
}
