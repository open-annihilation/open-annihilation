// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "skirmish.hpp"

#include "oa/base/bytes.hpp"
#include "oa/kingdoms/netgame/match_status/unit_stream.hpp"
#include "oa/kingdoms/sim/core/units.hpp"
#include "oa/kingdoms/sim/core/walk.hpp"
#include "oa/kingdoms/sim/movement/grades.hpp"
#include "oa/kingdoms/sim/orders/flying_goal.hpp"
#include "oa/kingdoms/sim/orders/order_queue.hpp"
#include "oa/netgame/transport/bitstream.hpp"
#include "oa/test/check.hpp"

#include <array>
#include <cstring>
#include <memory>
#include <string_view>

namespace {
using namespace oa::kingdoms;
using namespace oa::kingdoms::app;
using namespace oa::kingdoms::netgame::match_status;
namespace net = oa::netgame;
namespace movement = oa::kingdoms::sim::movement;
namespace orders = oa::kingdoms::sim::orders;

// clang-format off
// Reference cases, generated: set nkkxqyjnny, 9 cases. Do not edit by hand.
enum OwnerStreamFlyerBuffer : int8_t { owner_stream_flyer_game, owner_stream_flyer_defs, owner_stream_flyer_root, owner_stream_flyer_settings, owner_stream_flyer_sender, owner_stream_flyer_units, owner_stream_flyer_motion_flyer, owner_stream_flyer_motion_ground, owner_stream_flyer_remote_flyer, owner_stream_flyer_remote_path, owner_stream_flyer_flyer_methods, owner_stream_flyer_ground_methods, owner_stream_flyer_goal_buf, owner_stream_flyer_stream };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct OwnerStreamFlyerRef {
    int8_t buffer{};
    int64_t offset{};
};
struct OwnerStreamFlyerCase {
    const char* name{};
    OwnerStreamFlyerRef player{};
    OwnerStreamFlyerRef packet{};
    OwnerStreamFlyerRef game_units_begin{};
    OwnerStreamFlyerRef game_units_end{};
    uint32_t game_count{};
    uint32_t game_bits{};
    OwnerStreamFlyerRef game_defs{};
    uint32_t game_map_bits_x{};
    uint32_t game_map_bits_y{};
    uint32_t defs_ground_trait{};
    uint32_t defs_flyer_trait{};
    OwnerStreamFlyerRef root_settings{};
    int32_t settings_modulus{};
    uint32_t sender_used{};
    uint32_t sender_tick{};
    OwnerStreamFlyerRef sender_start{};
    OwnerStreamFlyerRef sender_last{};
    uint8_t sender_role{};
    uint16_t units_type0{};
    OwnerStreamFlyerRef units_motion0{};
    OwnerStreamFlyerRef units_seat0{};
    uint32_t units_flags0{};
    uint16_t units_type1{};
    OwnerStreamFlyerRef units_motion1{};
    OwnerStreamFlyerRef units_seat1{};
    uint32_t units_flags1{};
    uint16_t units_type2{};
    OwnerStreamFlyerRef units_motion2{};
    int16_t units_footx2{};
    int16_t units_footz2{};
    OwnerStreamFlyerRef units_seat2{};
    uint32_t units_flags2{};
    OwnerStreamFlyerRef motion_flyer_driver{};
    OwnerStreamFlyerRef motion_ground_driver{};
    uint32_t motion_ground_due{};
    OwnerStreamFlyerRef remote_flyer_methods{};
    OwnerStreamFlyerRef remote_flyer_goal{};
    OwnerStreamFlyerRef remote_flyer_unit{};
    OwnerStreamFlyerRef remote_path_methods{};
    OwnerStreamFlyerRef remote_path_goal{};
    OwnerStreamFlyerRef remote_path_unit{};
    uint32_t flyer_methods_apply{};
    uint32_t ground_methods_apply{};
    uint32_t stream_part0{};
    uint32_t stream_part1{};
    uint32_t stream_part2{};
    uint32_t stream_part3{};
    uint32_t stream_part4{};
    uint32_t stream_part5{};
    uint32_t stream_part6{};
    uint32_t stream_part7{};
    uint32_t stream_part8{};
    uint32_t stream_part9{};
    uint32_t stream_part10{};
    uint32_t stream_part11{};
    uint32_t stream_part12{};
    uint32_t stream_part13{};
    uint32_t stream_part14{};
    uint32_t stream_part15{};
    OwnerStreamFlyerRef match{};
    OwnerStreamFlyerRef holder{};
    /// Index into owner_stream_flyer_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into owner_stream_flyer_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr OwnerStreamFlyerCase owner_stream_flyer_cases[] = {
    {"unheld flyer kind 0", {owner_stream_flyer_sender, 0}, {owner_stream_flyer_stream, 0}, {owner_stream_flyer_units, 0}, {owner_stream_flyer_units, 624}, 4u, 3u, {owner_stream_flyer_defs, 0}, 9u, 10u, 0u, 2048u, {owner_stream_flyer_settings, 0}, 3, 1u, 0u, {owner_stream_flyer_units, 0}, {owner_stream_flyer_units, 624}, 3u, 0u, {-1, 0}, {owner_stream_flyer_sender, 0}, 0u, 2u, {owner_stream_flyer_motion_flyer, 0}, {owner_stream_flyer_sender, 0}, 16777216u, 1u, {owner_stream_flyer_motion_ground, 0}, 3, 4, {owner_stream_flyer_sender, 0}, 16777216u, {owner_stream_flyer_remote_flyer, 0}, {owner_stream_flyer_remote_path, 0}, 7u, {owner_stream_flyer_flyer_methods, 0}, {-1, 0}, {owner_stream_flyer_units, 312}, {owner_stream_flyer_ground_methods, 0}, {-1, 0}, {owner_stream_flyer_units, 624}, 14358288u, 13350160u, 167788588u, 0u, 2147467776u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {owner_stream_flyer_game, 0}, {owner_stream_flyer_root, 0}, 0, 1, 0, 5},
    {"unheld flyer kind 1", {owner_stream_flyer_sender, 0}, {owner_stream_flyer_stream, 0}, {owner_stream_flyer_units, 0}, {owner_stream_flyer_units, 624}, 4u, 3u, {owner_stream_flyer_defs, 0}, 9u, 10u, 0u, 2048u, {owner_stream_flyer_settings, 0}, 3, 1u, 0u, {owner_stream_flyer_units, 0}, {owner_stream_flyer_units, 624}, 3u, 0u, {-1, 0}, {owner_stream_flyer_sender, 0}, 0u, 2u, {owner_stream_flyer_motion_flyer, 0}, {owner_stream_flyer_sender, 0}, 16777216u, 1u, {owner_stream_flyer_motion_ground, 0}, 3, 4, {owner_stream_flyer_sender, 0}, 16777216u, {owner_stream_flyer_remote_flyer, 0}, {owner_stream_flyer_remote_path, 0}, 7u, {owner_stream_flyer_flyer_methods, 0}, {-1, 0}, {owner_stream_flyer_units, 312}, {owner_stream_flyer_ground_methods, 0}, {-1, 0}, {owner_stream_flyer_units, 624}, 14358288u, 13350160u, 184565804u, 0u, 15673856u, 603979776u, 1182795776u, 138412034u, 44040192u, 207618048u, 8388512u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {owner_stream_flyer_game, 0}, {owner_stream_flyer_root, 0}, 1, 1, 5, 5},
    {"unheld flyer kind 2", {owner_stream_flyer_sender, 0}, {owner_stream_flyer_stream, 0}, {owner_stream_flyer_units, 0}, {owner_stream_flyer_units, 624}, 4u, 3u, {owner_stream_flyer_defs, 0}, 9u, 10u, 0u, 2048u, {owner_stream_flyer_settings, 0}, 3, 1u, 0u, {owner_stream_flyer_units, 0}, {owner_stream_flyer_units, 624}, 3u, 0u, {-1, 0}, {owner_stream_flyer_sender, 0}, 0u, 2u, {owner_stream_flyer_motion_flyer, 0}, {owner_stream_flyer_sender, 0}, 16777216u, 1u, {owner_stream_flyer_motion_ground, 0}, 3, 4, {owner_stream_flyer_sender, 0}, 16777216u, {owner_stream_flyer_remote_flyer, 0}, {owner_stream_flyer_remote_path, 0}, 7u, {owner_stream_flyer_flyer_methods, 0}, {-1, 0}, {owner_stream_flyer_units, 312}, {owner_stream_flyer_ground_methods, 0}, {-1, 0}, {owner_stream_flyer_units, 624}, 14358288u, 13350160u, 201343020u, 0u, 1073754624u, 2147483652u, 3221225480u, 67108876u, 134217728u, 201326592u, 3512320000u, 65535u, 0u, 0u, 0u, 0u, 0u, 0u, {owner_stream_flyer_game, 0}, {owner_stream_flyer_root, 0}, 2, 1, 10, 5},
    {"held flyer kind 0", {owner_stream_flyer_sender, 0}, {owner_stream_flyer_stream, 0}, {owner_stream_flyer_units, 0}, {owner_stream_flyer_units, 624}, 4u, 3u, {owner_stream_flyer_defs, 0}, 9u, 10u, 0u, 2048u, {owner_stream_flyer_settings, 0}, 3, 1u, 0u, {owner_stream_flyer_units, 0}, {owner_stream_flyer_units, 624}, 3u, 0u, {-1, 0}, {owner_stream_flyer_sender, 0}, 0u, 2u, {owner_stream_flyer_motion_flyer, 0}, {owner_stream_flyer_sender, 0}, 16777216u, 1u, {owner_stream_flyer_motion_ground, 0}, 3, 4, {owner_stream_flyer_sender, 0}, 16777216u, {owner_stream_flyer_remote_flyer, 0}, {owner_stream_flyer_remote_path, 0}, 7u, {owner_stream_flyer_flyer_methods, 0}, {-1, 0}, {owner_stream_flyer_units, 312}, {owner_stream_flyer_ground_methods, 0}, {-1, 0}, {owner_stream_flyer_units, 624}, 14358288u, 13350160u, 218120236u, 16777216u, 2147467776u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {owner_stream_flyer_game, 0}, {owner_stream_flyer_root, 0}, 3, 1, 15, 6},
    {"held flyer kind 1", {owner_stream_flyer_sender, 0}, {owner_stream_flyer_stream, 0}, {owner_stream_flyer_units, 0}, {owner_stream_flyer_units, 624}, 4u, 3u, {owner_stream_flyer_defs, 0}, 9u, 10u, 0u, 2048u, {owner_stream_flyer_settings, 0}, 3, 1u, 0u, {owner_stream_flyer_units, 0}, {owner_stream_flyer_units, 624}, 3u, 0u, {-1, 0}, {owner_stream_flyer_sender, 0}, 0u, 2u, {owner_stream_flyer_motion_flyer, 0}, {owner_stream_flyer_sender, 0}, 16777216u, 1u, {owner_stream_flyer_motion_ground, 0}, 3, 4, {owner_stream_flyer_sender, 0}, 16777216u, {owner_stream_flyer_remote_flyer, 0}, {owner_stream_flyer_remote_path, 0}, 7u, {owner_stream_flyer_flyer_methods, 0}, {-1, 0}, {owner_stream_flyer_units, 312}, {owner_stream_flyer_ground_methods, 0}, {-1, 0}, {owner_stream_flyer_units, 624}, 14358288u, 13350160u, 234897452u, 16777216u, 264704u, 2720u, 512u, 4288679648u, 127u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {owner_stream_flyer_game, 0}, {owner_stream_flyer_root, 0}, 4, 18, 21, 7},
    {"held flyer kind 2", {owner_stream_flyer_sender, 0}, {owner_stream_flyer_stream, 0}, {owner_stream_flyer_units, 0}, {owner_stream_flyer_units, 624}, 4u, 3u, {owner_stream_flyer_defs, 0}, 9u, 10u, 0u, 2048u, {owner_stream_flyer_settings, 0}, 3, 1u, 0u, {owner_stream_flyer_units, 0}, {owner_stream_flyer_units, 624}, 3u, 0u, {-1, 0}, {owner_stream_flyer_sender, 0}, 0u, 2u, {owner_stream_flyer_motion_flyer, 0}, {owner_stream_flyer_sender, 0}, 16777216u, 1u, {owner_stream_flyer_motion_ground, 0}, 3, 4, {owner_stream_flyer_sender, 0}, 16777216u, {owner_stream_flyer_remote_flyer, 0}, {owner_stream_flyer_remote_path, 0}, 7u, {owner_stream_flyer_flyer_methods, 0}, {-1, 0}, {owner_stream_flyer_units, 312}, {owner_stream_flyer_ground_methods, 0}, {-1, 0}, {owner_stream_flyer_units, 624}, 14358288u, 13350160u, 251674668u, 16777216u, 1073754624u, 2147483652u, 3221225480u, 67108876u, 134217728u, 201326592u, 3512320000u, 65535u, 0u, 0u, 0u, 0u, 0u, 0u, {owner_stream_flyer_game, 0}, {owner_stream_flyer_root, 0}, 22, 20, 28, 7},
    {"unheld flyer kind 1 then ground", {owner_stream_flyer_sender, 0}, {owner_stream_flyer_stream, 0}, {owner_stream_flyer_units, 0}, {owner_stream_flyer_units, 624}, 4u, 3u, {owner_stream_flyer_defs, 0}, 9u, 10u, 0u, 2048u, {owner_stream_flyer_settings, 0}, 3, 1u, 0u, {owner_stream_flyer_units, 0}, {owner_stream_flyer_units, 624}, 3u, 0u, {-1, 0}, {owner_stream_flyer_sender, 0}, 0u, 2u, {owner_stream_flyer_motion_flyer, 0}, {owner_stream_flyer_sender, 0}, 16777216u, 1u, {owner_stream_flyer_motion_ground, 0}, 3, 4, {owner_stream_flyer_sender, 0}, 16777216u, {owner_stream_flyer_remote_flyer, 0}, {owner_stream_flyer_remote_path, 0}, 7u, {owner_stream_flyer_flyer_methods, 0}, {-1, 0}, {owner_stream_flyer_units, 312}, {owner_stream_flyer_ground_methods, 0}, {-1, 0}, {owner_stream_flyer_units, 624}, 14358288u, 13350160u, 268451884u, 0u, 15673856u, 603979776u, 1182795776u, 138412034u, 44040192u, 207618048u, 2491416864u, 4199049234u, 4095u, 0u, 0u, 0u, 0u, 0u, {owner_stream_flyer_game, 0}, {owner_stream_flyer_root, 0}, 42, 9, 35, 5},
    {"unheld flyer kind 2 then ground", {owner_stream_flyer_sender, 0}, {owner_stream_flyer_stream, 0}, {owner_stream_flyer_units, 0}, {owner_stream_flyer_units, 624}, 4u, 3u, {owner_stream_flyer_defs, 0}, 9u, 10u, 0u, 2048u, {owner_stream_flyer_settings, 0}, 3, 1u, 0u, {owner_stream_flyer_units, 0}, {owner_stream_flyer_units, 624}, 3u, 0u, {-1, 0}, {owner_stream_flyer_sender, 0}, 0u, 2u, {owner_stream_flyer_motion_flyer, 0}, {owner_stream_flyer_sender, 0}, 16777216u, 1u, {owner_stream_flyer_motion_ground, 0}, 3, 4, {owner_stream_flyer_sender, 0}, 16777216u, {owner_stream_flyer_remote_flyer, 0}, {owner_stream_flyer_remote_path, 0}, 7u, {owner_stream_flyer_flyer_methods, 0}, {-1, 0}, {owner_stream_flyer_units, 312}, {owner_stream_flyer_ground_methods, 0}, {-1, 0}, {owner_stream_flyer_units, 624}, 14358288u, 13350160u, 285229100u, 0u, 1073754624u, 2147483652u, 3221225480u, 67108876u, 134217728u, 201326592u, 291094528u, 2366701570u, 1168272100u, 4228706563u, 1023u, 0u, 0u, 0u, {owner_stream_flyer_game, 0}, {owner_stream_flyer_root, 0}, 51, 12, 40, 5},
    {"unheld ground", {owner_stream_flyer_sender, 0}, {owner_stream_flyer_stream, 0}, {owner_stream_flyer_units, 0}, {owner_stream_flyer_units, 624}, 4u, 3u, {owner_stream_flyer_defs, 0}, 9u, 10u, 0u, 2048u, {owner_stream_flyer_settings, 0}, 3, 1u, 0u, {owner_stream_flyer_units, 0}, {owner_stream_flyer_units, 624}, 3u, 0u, {-1, 0}, {owner_stream_flyer_sender, 0}, 0u, 2u, {owner_stream_flyer_motion_flyer, 0}, {owner_stream_flyer_sender, 0}, 16777216u, 1u, {owner_stream_flyer_motion_ground, 0}, 3, 4, {owner_stream_flyer_sender, 0}, 16777216u, {owner_stream_flyer_remote_flyer, 0}, {owner_stream_flyer_remote_path, 0}, 7u, {owner_stream_flyer_flyer_methods, 0}, {-1, 0}, {owner_stream_flyer_units, 312}, {owner_stream_flyer_ground_methods, 0}, {-1, 0}, {owner_stream_flyer_units, 624}, 14358288u, 13350160u, 302006316u, 0u, 1813195008u, 536865456u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {owner_stream_flyer_game, 0}, {owner_stream_flyer_root, 0}, 63, 1, 45, 5},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct OwnerStreamFlyerChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr OwnerStreamFlyerChange owner_stream_flyer_changes[] = {
    {owner_stream_flyer_sender, 24, 0x0a},
    {owner_stream_flyer_sender, 24, 0x0b},
    {owner_stream_flyer_sender, 24, 0x0c},
    {owner_stream_flyer_sender, 24, 0x0d},
    {owner_stream_flyer_sender, 24, 0x0e},
    {owner_stream_flyer_remote_flyer, 5, 0xca},
    {owner_stream_flyer_remote_flyer, 6, 0x01},
    {owner_stream_flyer_remote_flyer, 7, 0x38},
    {owner_stream_flyer_goal_buf, 0, 0x10},
    {owner_stream_flyer_goal_buf, 1, 0xfb},
    {owner_stream_flyer_goal_buf, 2, 0xba},
    {owner_stream_flyer_goal_buf, 8, 0x20},
    {owner_stream_flyer_goal_buf, 18, 0x38},
    {owner_stream_flyer_goal_buf, 19, 0xc1},
    {owner_stream_flyer_goal_buf, 20, 0x01},
    {owner_stream_flyer_goal_buf, 21, 0x38},
    {owner_stream_flyer_goal_buf, 22, 0x10},
    {owner_stream_flyer_goal_buf, 23, 0x57},
    {owner_stream_flyer_goal_buf, 24, 0xcd},
    {owner_stream_flyer_goal_buf, 40, 0x55},
    {owner_stream_flyer_goal_buf, 44, 0x10},
    {owner_stream_flyer_goal_buf, 48, 0x77},
    {owner_stream_flyer_sender, 24, 0x0f},
    {owner_stream_flyer_remote_flyer, 5, 0xca},
    {owner_stream_flyer_remote_flyer, 6, 0x01},
    {owner_stream_flyer_remote_flyer, 7, 0x38},
    {owner_stream_flyer_goal_buf, 0, 0x10},
    {owner_stream_flyer_goal_buf, 1, 0x6c},
    {owner_stream_flyer_goal_buf, 2, 0x81},
    {owner_stream_flyer_goal_buf, 8, 0x01},
    {owner_stream_flyer_goal_buf, 12, 0x11},
    {owner_stream_flyer_goal_buf, 16, 0x22},
    {owner_stream_flyer_goal_buf, 20, 0x33},
    {owner_stream_flyer_goal_buf, 23, 0x10},
    {owner_stream_flyer_goal_buf, 27, 0x20},
    {owner_stream_flyer_goal_buf, 31, 0x30},
    {owner_stream_flyer_goal_buf, 36, 0x67},
    {owner_stream_flyer_goal_buf, 37, 0x45},
    {owner_stream_flyer_goal_buf, 40, 0x38},
    {owner_stream_flyer_goal_buf, 41, 0xc1},
    {owner_stream_flyer_goal_buf, 42, 0x01},
    {owner_stream_flyer_goal_buf, 43, 0x38},
    {owner_stream_flyer_sender, 24, 0x10},
    {owner_stream_flyer_motion_ground, 48, 0x00},
    {owner_stream_flyer_motion_ground, 53, 0xa4},
    {owner_stream_flyer_motion_ground, 54, 0x14},
    {owner_stream_flyer_remote_path, 12, 0x68},
    {owner_stream_flyer_remote_path, 13, 0x02},
    {owner_stream_flyer_remote_path, 14, 0x60},
    {owner_stream_flyer_remote_path, 15, 0x03},
    {owner_stream_flyer_remote_path, 24, 0x01},
    {owner_stream_flyer_sender, 24, 0x11},
    {owner_stream_flyer_motion_ground, 48, 0x00},
    {owner_stream_flyer_remote_path, 12, 0x45},
    {owner_stream_flyer_remote_path, 13, 0x03},
    {owner_stream_flyer_remote_path, 14, 0x78},
    {owner_stream_flyer_remote_path, 15, 0x06},
    {owner_stream_flyer_remote_path, 24, 0x01},
    {owner_stream_flyer_remote_path, 28, 0x01},
    {owner_stream_flyer_remote_path, 32, 0x68},
    {owner_stream_flyer_remote_path, 33, 0x24},
    {owner_stream_flyer_remote_path, 34, 0x57},
    {owner_stream_flyer_remote_path, 35, 0x13},
    {owner_stream_flyer_sender, 24, 0x12},
};
enum OwnerStreamFlyerCalled : uint8_t { owner_stream_flyer_calls_move, owner_stream_flyer_calls_settle, owner_stream_flyer_calls_full, owner_stream_flyer_calls_alloc, owner_stream_flyer_calls_set_mode };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct OwnerStreamFlyerCall {
    OwnerStreamFlyerCalled called{};
    uint8_t argument_count{};
    OwnerStreamFlyerRef arguments[3]{};
    OwnerStreamFlyerRef result{};
};
inline constexpr OwnerStreamFlyerCall owner_stream_flyer_calls[] = {
    {owner_stream_flyer_calls_move, 2, {{owner_stream_flyer_motion_flyer, 0}, {owner_stream_flyer_units, 312}}, {-1, 0}},
    {owner_stream_flyer_calls_settle, 1, {{owner_stream_flyer_units, 312}}, {-1, 0}},
    {owner_stream_flyer_calls_move, 2, {{owner_stream_flyer_motion_ground, 0}, {owner_stream_flyer_units, 624}}, {-1, 0}},
    {owner_stream_flyer_calls_settle, 1, {{owner_stream_flyer_units, 624}}, {-1, 0}},
    {owner_stream_flyer_calls_full, 2, {{-2, 0}, {owner_stream_flyer_units, 312}}, {-1, 0}},
    {owner_stream_flyer_calls_move, 2, {{owner_stream_flyer_motion_flyer, 0}, {owner_stream_flyer_units, 312}}, {-1, 0}},
    {owner_stream_flyer_calls_settle, 1, {{owner_stream_flyer_units, 312}}, {-1, 0}},
    {owner_stream_flyer_calls_move, 2, {{owner_stream_flyer_motion_ground, 0}, {owner_stream_flyer_units, 624}}, {-1, 0}},
    {owner_stream_flyer_calls_settle, 1, {{owner_stream_flyer_units, 624}}, {-1, 0}},
    {owner_stream_flyer_calls_full, 2, {{-2, 0}, {owner_stream_flyer_units, 624}}, {-1, 0}},
    {owner_stream_flyer_calls_move, 2, {{owner_stream_flyer_motion_flyer, 0}, {owner_stream_flyer_units, 312}}, {-1, 0}},
    {owner_stream_flyer_calls_settle, 1, {{owner_stream_flyer_units, 312}}, {-1, 0}},
    {owner_stream_flyer_calls_move, 2, {{owner_stream_flyer_motion_ground, 0}, {owner_stream_flyer_units, 624}}, {-1, 0}},
    {owner_stream_flyer_calls_settle, 1, {{owner_stream_flyer_units, 624}}, {-1, 0}},
    {owner_stream_flyer_calls_full, 2, {{-2, 0}, {owner_stream_flyer_units, 0}}, {-1, 0}},
    {owner_stream_flyer_calls_set_mode, 3, {{owner_stream_flyer_motion_flyer, 0}, {owner_stream_flyer_units, 312}, {-1, 2}}, {-1, 0}},
    {owner_stream_flyer_calls_move, 2, {{owner_stream_flyer_motion_flyer, 0}, {owner_stream_flyer_units, 312}}, {-1, 0}},
    {owner_stream_flyer_calls_settle, 1, {{owner_stream_flyer_units, 312}}, {-1, 0}},
    {owner_stream_flyer_calls_move, 2, {{owner_stream_flyer_motion_ground, 0}, {owner_stream_flyer_units, 624}}, {-1, 0}},
    {owner_stream_flyer_calls_settle, 1, {{owner_stream_flyer_units, 624}}, {-1, 0}},
    {owner_stream_flyer_calls_full, 2, {{-2, 0}, {owner_stream_flyer_units, 312}}, {-1, 0}},
    {owner_stream_flyer_calls_alloc, 1, {{-1, 54}}, {owner_stream_flyer_goal_buf, 0}},
    {owner_stream_flyer_calls_set_mode, 3, {{owner_stream_flyer_motion_flyer, 0}, {owner_stream_flyer_units, 312}, {-1, 1}}, {-1, 0}},
    {owner_stream_flyer_calls_move, 2, {{owner_stream_flyer_motion_flyer, 0}, {owner_stream_flyer_units, 312}}, {-1, 0}},
    {owner_stream_flyer_calls_settle, 1, {{owner_stream_flyer_units, 312}}, {-1, 0}},
    {owner_stream_flyer_calls_move, 2, {{owner_stream_flyer_motion_ground, 0}, {owner_stream_flyer_units, 624}}, {-1, 0}},
    {owner_stream_flyer_calls_settle, 1, {{owner_stream_flyer_units, 624}}, {-1, 0}},
    {owner_stream_flyer_calls_full, 2, {{-2, 0}, {owner_stream_flyer_units, 624}}, {-1, 0}},
    {owner_stream_flyer_calls_alloc, 1, {{-1, 44}}, {owner_stream_flyer_goal_buf, 0}},
    {owner_stream_flyer_calls_set_mode, 3, {{owner_stream_flyer_motion_flyer, 0}, {owner_stream_flyer_units, 312}, {-1, 3}}, {-1, 0}},
    {owner_stream_flyer_calls_move, 2, {{owner_stream_flyer_motion_flyer, 0}, {owner_stream_flyer_units, 312}}, {-1, 0}},
    {owner_stream_flyer_calls_settle, 1, {{owner_stream_flyer_units, 312}}, {-1, 0}},
    {owner_stream_flyer_calls_move, 2, {{owner_stream_flyer_motion_ground, 0}, {owner_stream_flyer_units, 624}}, {-1, 0}},
    {owner_stream_flyer_calls_settle, 1, {{owner_stream_flyer_units, 624}}, {-1, 0}},
    {owner_stream_flyer_calls_full, 2, {{-2, 0}, {owner_stream_flyer_units, 0}}, {-1, 0}},
    {owner_stream_flyer_calls_move, 2, {{owner_stream_flyer_motion_flyer, 0}, {owner_stream_flyer_units, 312}}, {-1, 0}},
    {owner_stream_flyer_calls_settle, 1, {{owner_stream_flyer_units, 312}}, {-1, 0}},
    {owner_stream_flyer_calls_move, 2, {{owner_stream_flyer_motion_ground, 0}, {owner_stream_flyer_units, 624}}, {-1, 0}},
    {owner_stream_flyer_calls_settle, 1, {{owner_stream_flyer_units, 624}}, {-1, 0}},
    {owner_stream_flyer_calls_full, 2, {{-2, 0}, {owner_stream_flyer_units, 312}}, {-1, 0}},
    {owner_stream_flyer_calls_move, 2, {{owner_stream_flyer_motion_flyer, 0}, {owner_stream_flyer_units, 312}}, {-1, 0}},
    {owner_stream_flyer_calls_settle, 1, {{owner_stream_flyer_units, 312}}, {-1, 0}},
    {owner_stream_flyer_calls_move, 2, {{owner_stream_flyer_motion_ground, 0}, {owner_stream_flyer_units, 624}}, {-1, 0}},
    {owner_stream_flyer_calls_settle, 1, {{owner_stream_flyer_units, 624}}, {-1, 0}},
    {owner_stream_flyer_calls_full, 2, {{-2, 0}, {owner_stream_flyer_units, 624}}, {-1, 0}},
    {owner_stream_flyer_calls_move, 2, {{owner_stream_flyer_motion_flyer, 0}, {owner_stream_flyer_units, 312}}, {-1, 0}},
    {owner_stream_flyer_calls_settle, 1, {{owner_stream_flyer_units, 312}}, {-1, 0}},
    {owner_stream_flyer_calls_move, 2, {{owner_stream_flyer_motion_ground, 0}, {owner_stream_flyer_units, 624}}, {-1, 0}},
    {owner_stream_flyer_calls_settle, 1, {{owner_stream_flyer_units, 624}}, {-1, 0}},
    {owner_stream_flyer_calls_full, 2, {{-2, 0}, {owner_stream_flyer_units, 0}}, {-1, 0}},
};
// End of reference cases nkkxqyjnny.
// clang-format on

/// Literal bit positions from the recorded cases' stream cursors.
struct RecordedBits {
    size_t unit_count{};
    std::array<size_t, 2> after_unit{};
    size_t at_full{};
    size_t flyer_skips{};
};

inline constexpr std::array<RecordedBits, std::size(owner_stream_flyer_cases)> recorded_bits{{
    {1, {79, 0}, 95, 1},     // unheld flyer kind 0
    {1, {263, 0}, 279, 1},   // unheld flyer kind 1
    {1, {288, 0}, 304, 1},   // unheld flyer kind 2
    {1, {79, 0}, 95, 0},     // held flyer kind 0
    {1, {183, 0}, 199, 0},   // held flyer kind 1
    {1, {288, 0}, 304, 0},   // held flyer kind 2
    {2, {263, 316}, 332, 1}, // unheld flyer kind 1 then ground
    {2, {288, 378}, 394, 1}, // unheld flyer kind 2 then ground
    {1, {109, 0}, 125, 0},   // unheld ground
}};

constexpr oa_ref32 k_unit_pool_base = 0x1000u;

size_t bit_position(const net::BitReader& reader) {
    return static_cast<size_t>(reader.word_index) * net::bit_stream_word_bits + reader.bit_position;
}

std::array<uint8_t, 64> payload_bytes(const OwnerStreamFlyerCase& row) {
    const uint32_t words[]{
        row.stream_part0,
        row.stream_part1,
        row.stream_part2,
        row.stream_part3,
        row.stream_part4,
        row.stream_part5,
        row.stream_part6,
        row.stream_part7,
        row.stream_part8,
        row.stream_part9,
        row.stream_part10,
        row.stream_part11,
        row.stream_part12,
        row.stream_part13,
        row.stream_part14,
        row.stream_part15,
    };
    std::array<uint8_t, sizeof words> bytes{};
    for (size_t i = 0; i < std::size(words); ++i)
        oa::base::bytes::store_le32(bytes.data() + i * sizeof(uint32_t), words[i]);
    return bytes;
}

struct Fixture {
    std::unique_ptr<KingdomsGame> game{std::make_unique<KingdomsGame>()};
    std::array<KingdomsUnitDef, 4> defs{};
    std::array<KingdomsUnit, 4> units{};
    std::array<movement::Motion, 2> motions{};
    std::array<movement::Navigator, 1> paths{};
    std::array<movement::RemotePath, 1> remote_paths{};
    std::array<movement::LocalFlyer, 1> local_flyers{};
    std::array<movement::RemoteFlyer, 1> remote_flyers{};
    std::array<uint8_t, 6 * orders::goal_slot_bytes> goal_bytes{};
    std::array<uint8_t, 6> goal_used{};
    orders::GoalStore goal_store{
        goal_bytes.data(), goal_used.data(), static_cast<uint32_t>(goal_used.size())
    };
    orders::OrderQueueEnv order_queue{};
    sim::core::units::UnitEnv world{};
    sim::core::walk::WalkHooks walk{};
    std::string_view load_failure{};
    uint32_t released_goal{};
    int32_t released_flag{};
    uint32_t release_count{};
    uint32_t activity_count{};
    uint32_t activity_mode{};
    uint32_t move_count{};
    uint32_t settle_count{};
    uint32_t full_count{};
    size_t full_bit_pos{};
    const KingdomsUnit* full_unit{};
    std::array<OwnerStreamFlyerCalled, 16> seen_calls{};
    std::array<int64_t, 16> seen_offsets{};
    size_t seen_call_count{};

    explicit Fixture(const OwnerStreamFlyerCase& row) {
        game->unit_array_begin = k_unit_pool_base;
        game->unit_def_count = row.game_count;
        game->type_id_bits = row.game_bits;
        game->map_bits_x = row.game_map_bits_x;
        game->map_bits_y = row.game_map_bits_y;
        defs[1].trait_flags = row.defs_ground_trait;
        defs[2].trait_flags = row.defs_flyer_trait;
        auto& player = game->players[0];
        player.occupied = row.sender_used;
        player.status = row.sender_role;
        player.body_tick = row.sender_tick;
        player.units_begin = 1;
        player.units_end = 3;

        units[1].slot_index = 1;
        units[1].type_index = row.units_type0;
        units[1].def = row.units_type0;
        units[1].motion = 0;
        units[1].seat = 1;
        units[1].flags = row.units_flags0;

        units[2].slot_index = 2;
        units[2].type_index = row.units_type1;
        units[2].def = row.units_type1;
        units[2].motion = 1;
        units[2].seat = 1;
        units[2].flags = row.units_flags1;

        units[3].slot_index = 3;
        units[3].type_index = row.units_type2;
        units[3].def = row.units_type2;
        units[3].motion = 2;
        units[3].footprint_x = row.units_footx2;
        units[3].footprint_z = row.units_footz2;
        units[3].seat = 1;
        units[3].flags = row.units_flags2;

        // Navigator ranges: 1=local path, 2=remote path, 3=local flyer, 4=remote flyer.
        motions[0].navigator = 4;
        motions[1].navigator = 2;
        motions[1].due = row.motion_ground_due;
        remote_flyers[0].prefix.unit = 2;
        remote_paths[0].unit = 3;

        world.game = game.get();
        world.units = units.data();
        world.unit_count = static_cast<int32_t>(units.size());
        world.defs = defs.data();
        world.def_count = static_cast<int32_t>(defs.size());
        world.map.units_end = units.data() + units.size() - 1;
        world.motion.blocks = motions.data();
        world.motion.capacity = static_cast<int32_t>(motions.size());
        world.motion.paths = paths;
        world.motion.remote_paths = remote_paths;
        world.motion.local_flyers = local_flyers;
        world.motion.remote_flyers = remote_flyers;

        walk.context = this;
        walk.record_at =
            [](void* context, sim::core::walk::RecordKind kind, oa_ref32 ref) -> void* {
            auto& self = *static_cast<Fixture*>(context);
            if (kind == sim::core::walk::RecordKind::player && ref == 1)
                return &self.game->players[0];
            return nullptr;
        };
        walk.world.motion.context = this;
        walk.world.motion.send_activity =
            [](void* context, KingdomsUnit& unit, int32_t mode, int32_t flag) {
                auto& self = *static_cast<Fixture*>(context);
                ++self.activity_count;
                self.activity_mode = flag == 0 ? static_cast<uint32_t>(mode) : 0u;
                (void)unit;
            };

        order_queue.game = game.get();
        order_queue.units = units.data();
        order_queue.unit_count = static_cast<uint32_t>(units.size());
        order_queue.hooks.context = this;
        order_queue.hooks.release_goal = [](void* context, oa_ref32 goal, int32_t flag) {
            auto& self = *static_cast<Fixture*>(context);
            self.released_goal = goal;
            self.released_flag = flag;
            ++self.release_count;
        };
    }

    OwnerStream make_stream() {
        return {
            world,
            goal_store,
            order_queue,
            walk,
            load_failure,
            this,
            [](void* owner, KingdomsUnit& unit) {
                auto& self = *static_cast<Fixture*>(owner);
                ++self.move_count;
                if (self.seen_call_count < self.seen_calls.size()) {
                    self.seen_calls[self.seen_call_count] = owner_stream_flyer_calls_move;
                    self.seen_offsets[self.seen_call_count] =
                        (static_cast<int64_t>(&unit - (self.units.data() + 1))) *
                        static_cast<int64_t>(sizeof(KingdomsUnit));
                    ++self.seen_call_count;
                }
            },
            [](void* owner, KingdomsUnit& unit) {
                auto& self = *static_cast<Fixture*>(owner);
                ++self.settle_count;
                if (self.seen_call_count < self.seen_calls.size()) {
                    self.seen_calls[self.seen_call_count] = owner_stream_flyer_calls_settle;
                    self.seen_offsets[self.seen_call_count] =
                        (static_cast<int64_t>(&unit - (self.units.data() + 1))) *
                        static_cast<int64_t>(sizeof(KingdomsUnit));
                    ++self.seen_call_count;
                }
            },
            [](void* owner, KingdomsUnit& unit, net::BitReader& reader) {
                auto& self = *static_cast<Fixture*>(owner);
                ++self.full_count;
                self.full_unit = &unit;
                self.full_bit_pos = bit_position(reader);
                if (self.seen_call_count < self.seen_calls.size()) {
                    self.seen_calls[self.seen_call_count] = owner_stream_flyer_calls_full;
                    self.seen_offsets[self.seen_call_count] =
                        (static_cast<int64_t>(&unit - (self.units.data() + 1))) *
                        static_cast<int64_t>(sizeof(KingdomsUnit));
                    ++self.seen_call_count;
                }
            },
        };
    }
};

struct StreamProbe {
    UnitStreamHooks product{};
    std::array<size_t, 4> unit_bits{};
    size_t unit_bit_count{};
    size_t flyer_calls{};
    size_t flyer_releases{};
};

void check_recorded_case(size_t index) {
    const auto& row = owner_stream_flyer_cases[index];
    const auto& bits = recorded_bits[index];
    Fixture fixture(row);
    auto stream = fixture.make_stream();
    const UnitStreamHooks product = owner_stream(stream);
    OA_CHECK(product.delta != nullptr);
    OA_CHECK(product.ground != nullptr);
    OA_CHECK(product.flyer != nullptr);
    OA_CHECK(product.release_flyer != nullptr);
    OA_CHECK(product.move != nullptr);
    OA_CHECK(product.settle != nullptr);
    OA_CHECK(product.full != nullptr);

    StreamProbe probe{product};
    UnitStreamHooks observed{};
    observed.context = &probe;
    observed.delta = [](void* context, KingdomsUnit& unit, net::BitReader& reader) {
        auto& p = *static_cast<StreamProbe*>(context);
        p.product.delta(p.product.context, unit, reader);
        if (p.unit_bit_count < p.unit_bits.size())
            p.unit_bits[p.unit_bit_count++] = bit_position(reader);
    };
    observed.ground = [](void* context, net::BitReader& reader) {
        auto& p = *static_cast<StreamProbe*>(context);
        p.product.ground(p.product.context, reader);
        if (p.unit_bit_count < p.unit_bits.size())
            p.unit_bits[p.unit_bit_count++] = bit_position(reader);
    };
    if (product.flyer != nullptr) {
        observed.flyer = [](void* context, net::BitReader& reader) {
            auto& p = *static_cast<StreamProbe*>(context);
            ++p.flyer_calls;
            p.product.flyer(p.product.context, reader);
            if (p.unit_bit_count < p.unit_bits.size())
                p.unit_bits[p.unit_bit_count++] = bit_position(reader);
        };
    }
    if (product.release_flyer != nullptr) {
        observed.release_flyer = [](void* context) {
            auto& p = *static_cast<StreamProbe*>(context);
            ++p.flyer_releases;
            p.product.release_flyer(p.product.context);
        };
    }
    observed.move = [](void* context, KingdomsUnit& unit) {
        auto& p = *static_cast<StreamProbe*>(context);
        p.product.move(p.product.context, unit);
    };
    observed.settle = [](void* context, KingdomsUnit& unit) {
        auto& p = *static_cast<StreamProbe*>(context);
        p.product.settle(p.product.context, unit);
    };
    observed.full = [](void* context, KingdomsUnit& unit, net::BitReader& reader) {
        auto& p = *static_cast<StreamProbe*>(context);
        p.product.full(p.product.context, unit, reader);
    };

    const auto bytes = payload_bytes(row);
    KingdomsMatchSettings settings{};
    settings.unit_modulus = row.settings_modulus;
    const auto status =
        net_apply_unit_state(fixture.world, &fixture.game->players[0], bytes, settings, observed);
    OA_CHECK(status == net::WireError::ok);
    OA_CHECK(fixture.load_failure.empty());
    OA_CHECK(probe.flyer_calls == bits.flyer_skips);
    OA_CHECK(probe.flyer_releases == bits.flyer_skips);
    OA_CHECK(probe.unit_bit_count == bits.unit_count);
    for (size_t i = 0; i < bits.unit_count && i < probe.unit_bit_count; ++i)
        OA_CHECK(probe.unit_bits[i] == bits.after_unit[i]);
    OA_CHECK(fixture.full_count == 1u);
    OA_CHECK(fixture.full_bit_pos == bits.at_full);

    // Check recorded move, settle, full and set_mode calls.
    size_t expected_idx = 0;
    uint32_t expected_mode = 0;
    bool had_set_mode = false;
    bool had_alloc = false;
    int64_t expected_alloc_size = 0;
    for (uint32_t i = 0; i < row.call_count; ++i) {
        const auto& call = owner_stream_flyer_calls[row.first_call + i];
        if (call.called == owner_stream_flyer_calls_alloc) {
            had_alloc = true;
            expected_alloc_size = call.arguments[0].offset;
            continue;
        }
        if (call.called == owner_stream_flyer_calls_set_mode) {
            had_set_mode = true;
            expected_mode = static_cast<uint32_t>(call.arguments[2].offset);
            continue;
        }
        OA_CHECK(expected_idx < fixture.seen_call_count);
        if (expected_idx < fixture.seen_call_count) {
            OA_CHECK(fixture.seen_calls[expected_idx] == call.called);
            const auto& arg =
                call.arguments[call.called == owner_stream_flyer_calls_settle ? 0 : 1];
            OA_CHECK(arg.buffer == owner_stream_flyer_units);
            OA_CHECK(fixture.seen_offsets[expected_idx] == arg.offset);
            ++expected_idx;
        }
    }
    OA_CHECK(expected_idx == fixture.seen_call_count);
    if (had_set_mode)
        OA_CHECK((fixture.motions[0].flags & 3u) == expected_mode);

    // Check every recorded byte change on sender, motion_ground, remote_path and goal_buf.
    auto expected_player = KingdomsPlayer{};
    expected_player.occupied = row.sender_used;
    expected_player.status = row.sender_role;
    expected_player.body_tick = row.sender_tick;
    expected_player.units_begin = 1;
    expected_player.units_end = 3;

    movement::Motion expected_motion_ground{};
    expected_motion_ground.navigator = 2;
    expected_motion_ground.due = row.motion_ground_due;

    movement::RemotePath expected_path{};
    expected_path.unit = 3;

    std::array<uint8_t, 64> expected_goal{};
    for (uint32_t i = 0; i < row.change_count; ++i) {
        const auto& change = owner_stream_flyer_changes[row.first_change + i];
        if (change.buffer == owner_stream_flyer_sender) {
            OA_CHECK(change.offset < sizeof expected_player);
            reinterpret_cast<uint8_t*>(&expected_player)[change.offset] = change.value;
        } else if (change.buffer == owner_stream_flyer_motion_ground) {
            OA_CHECK(change.offset < sizeof expected_motion_ground);
            reinterpret_cast<uint8_t*>(&expected_motion_ground)[change.offset] = change.value;
        } else if (change.buffer == owner_stream_flyer_remote_path) {
            OA_CHECK(change.offset < sizeof expected_path);
            reinterpret_cast<uint8_t*>(&expected_path)[change.offset] = change.value;
        } else if (change.buffer == owner_stream_flyer_goal_buf) {
            OA_CHECK(change.offset < expected_goal.size());
            expected_goal[change.offset] = change.value;
        }
    }

    OA_CHECK(fixture.game->players[0].body_tick == expected_player.body_tick);
    OA_CHECK(
        std::memcmp(&fixture.motions[1], &expected_motion_ground, sizeof expected_motion_ground) ==
        0
    );
    OA_CHECK(std::memcmp(&fixture.remote_paths[0], &expected_path, sizeof expected_path) == 0);

    const oa_ref32 flyer_goal = fixture.remote_flyers[0].prefix.goal;
    if (!had_alloc) {
        OA_CHECK(flyer_goal == 0u);
        for (uint8_t used : fixture.goal_used)
            OA_CHECK(used == 0u);
    } else {
        OA_CHECK(flyer_goal != 0u);
        const oa_ref32 expected_unit_ref =
            k_unit_pool_base + static_cast<oa_ref32>(2u * sizeof(KingdomsUnit));
        if (expected_alloc_size == static_cast<int64_t>(sizeof(movement::VtolGoal))) {
            movement::VtolGoal got{};
            std::memcpy(&got, fixture.goal_store.slot(flyer_goal), sizeof got);
            movement::VtolGoal want{};
            std::memcpy(&want, expected_goal.data(), sizeof want);
            OA_CHECK(got.owner.kind == orders::flying_target_kind);
            OA_CHECK(got.unit == expected_unit_ref);
            OA_CHECK(got.flags == want.flags);
            OA_CHECK(got.position_x == want.position_x);
            OA_CHECK(got.position_y == want.position_y);
            OA_CHECK(got.position_z == want.position_z);
        } else {
            OA_CHECK(expected_alloc_size == static_cast<int64_t>(sizeof(orders::SeekGoal)));
            orders::SeekGoal got{};
            std::memcpy(&got, fixture.goal_store.slot(flyer_goal), sizeof got);
            orders::SeekGoal want{};
            std::memcpy(&want, expected_goal.data(), sizeof want);
            OA_CHECK(got.owner.kind == orders::seek_kind);
            OA_CHECK(got.unit == expected_unit_ref);
            OA_CHECK(got.flags == want.flags);
            OA_CHECK(got.point.x == want.point.x);
            OA_CHECK(got.point.y == want.point.y);
            OA_CHECK(got.point.z == want.point.z);
            OA_CHECK(got.step.x == want.step.x);
            OA_CHECK(got.step.y == want.step.y);
            OA_CHECK(got.step.z == want.step.z);
            OA_CHECK(got.heading == want.heading);
        }
    }

    // Pin the following ground unit's decoded position as explicit literals from the recorded cases.
    if (index == 6) {
        const int16_t got_x = fixture.remote_paths[0].points[0].x;
        const int16_t got_z = fixture.remote_paths[0].points[0].z;
        const int32_t got_count = fixture.remote_paths[0].count;
        const int16_t got_heading = fixture.motions[1].rest_heading;
        const uint16_t got_flags = fixture.motions[1].flags;
        OA_CHECK(got_x == 0x0268);
        OA_CHECK(got_z == 0x0360);
        OA_CHECK(got_count == 1);
        OA_CHECK(got_heading == static_cast<int16_t>(0xa400));
        OA_CHECK(got_flags == 0x0014u);
    } else if (index == 7) {
        const int16_t got_x = fixture.remote_paths[0].points[0].x;
        const int16_t got_z = fixture.remote_paths[0].points[0].z;
        const int32_t got_count = fixture.remote_paths[0].count;
        const uint32_t got_spare = fixture.remote_paths[0].spare;
        const uint32_t got_copied = fixture.remote_paths[0].copied;
        OA_CHECK(got_x == 0x0345);
        OA_CHECK(got_z == 0x0678);
        OA_CHECK(got_count == 1);
        OA_CHECK(got_spare == 1u);
        OA_CHECK(got_copied == 0x13572468u);
    }
}

/// Calls net_apply_unit_state directly with the unwrapped product owner_stream hooks.
void check_direct_unwrapped() {
    const auto& row = owner_stream_flyer_cases[6];
    Fixture fixture(row);
    auto stream = fixture.make_stream();
    const auto bytes = payload_bytes(row);
    KingdomsMatchSettings settings{};
    settings.unit_modulus = row.settings_modulus;
    const auto status = net_apply_unit_state(
        fixture.world, &fixture.game->players[0], bytes, settings, owner_stream(stream)
    );
    OA_CHECK(status == net::WireError::ok);
    OA_CHECK(fixture.full_bit_pos == 332u);
    OA_CHECK(fixture.remote_paths[0].points[0].x == 0x0268);
    OA_CHECK(fixture.remote_paths[0].points[0].z == 0x0360);
}

/// Replacing an active flyer goal releases the old slot, rebinds a target unit link,
/// and records a load failure on a truncated flyer stream.
void check_held_flyer_lifecycle() {
    // 1. Replace an existing goal on a held flyer.
    {
        const auto& row = owner_stream_flyer_cases[4];
        Fixture fixture(row);
        auto prior = orders::take_flying_goal(&fixture.goal_store);
        fixture.remote_flyers[0].prefix.goal = prior.token;
        auto stream = fixture.make_stream();
        const auto bytes = payload_bytes(row);
        KingdomsMatchSettings settings{};
        settings.unit_modulus = row.settings_modulus;
        const auto status = net_apply_unit_state(
            fixture.world, &fixture.game->players[0], bytes, settings, owner_stream(stream)
        );
        OA_CHECK(status == net::WireError::ok);
        OA_CHECK(fixture.release_count == 1u);
        OA_CHECK(fixture.released_goal == prior.token);
        OA_CHECK(fixture.released_flag == 1);
        OA_CHECK(fixture.goal_used[prior.token - 1u] == 0u);
        OA_CHECK(fixture.remote_flyers[0].prefix.goal != 0u);
        OA_CHECK(fixture.remote_flyers[0].prefix.goal != prior.token);
    }

    // 2. Held flyer goal with a live target unit rebinds the target link.
    {
        const auto& row = owner_stream_flyer_cases[4];
        Fixture fixture(row);
        auto stream = fixture.make_stream();
        std::array<uint8_t, 32> buf{};
        net::BitWriter writer{};
        net::bit_writer_init(&writer, buf.data(), buf.size() / 4);
        net::bit_writer_write(&writer, 0x2cu, 8);
        net::bit_writer_write(&writer, 32u, 16);
        net::bit_writer_write(&writer, 20u, 32);
        net::bit_writer_write(&writer, 1u, 16);   // slot 1 = held flyer
        net::bit_writer_write(&writer, 2u, 3);    // type 2 = flyer
        net::bit_writer_write(&writer, 1u, 2);    // tag 1 = VtolGoal
        net::bit_writer_write(&writer, 0x01u, 8); // range + target unit
        net::bit_writer_write(&writer, 5u, 16);   // piece
        net::bit_writer_write(&writer, 3u, 16);   // target slot 3 (alive ground unit)
        net::bit_writer_write(&writer, 1u, 2);    // mode
        net::bit_writer_write(&writer, 0xffffu, 16);
        KingdomsMatchSettings settings{};
        settings.unit_modulus = row.settings_modulus;
        const auto status = net_apply_unit_state(
            fixture.world, &fixture.game->players[0], buf, settings, owner_stream(stream)
        );
        OA_CHECK(status == net::WireError::ok);
        OA_CHECK(fixture.units[3].callback_list != 0u);
        OA_CHECK(fixture.remote_flyers[0].prefix.goal != 0u);
    }

    // 3. Truncated held flyer stream records the flight goal failure.
    {
        const auto& row = owner_stream_flyer_cases[4];
        Fixture fixture(row);
        auto stream = fixture.make_stream();
        auto truncated = payload_bytes(row);
        // Header declares 10 bytes: enough for header + slot/type, short of the flyer goal.
        oa::base::bytes::store_le16(truncated.data() + 1, 10u);
        const std::span<const uint8_t> short_packet(truncated.data(), 10);
        KingdomsMatchSettings settings{};
        settings.unit_modulus = row.settings_modulus;
        const auto status = net_apply_unit_state(
            fixture.world, &fixture.game->players[0], short_packet, settings, owner_stream(stream)
        );
        OA_CHECK(status == net::WireError::truncated);
        OA_CHECK(fixture.load_failure == "network flight goal");
    }

    // 4. Ground navigator right at the flyer range boundary stays on the ground path.
    {
        const auto& row = owner_stream_flyer_cases[6];
        Fixture fixture(row);
        fixture.world.motion.local_flyers = {};
        fixture.motions[0].navigator = 3;
        fixture.motions[1].navigator = 2;
        auto stream = fixture.make_stream();
        const auto bytes = payload_bytes(row);
        KingdomsMatchSettings settings{};
        settings.unit_modulus = row.settings_modulus;
        const auto status = net_apply_unit_state(
            fixture.world, &fixture.game->players[0], bytes, settings, owner_stream(stream)
        );
        OA_CHECK(status == net::WireError::ok);
        OA_CHECK(fixture.remote_paths[0].points[0].x == 0x0268);
        OA_CHECK(fixture.remote_paths[0].points[0].z == 0x0360);
    }
}

} // namespace

int main() {
    for (size_t i = 0; i < std::size(owner_stream_flyer_cases); ++i)
        check_recorded_case(i);
    check_direct_unwrapped();
    check_held_flyer_lifecycle();
    return oa::test::check_exit_status();
}
