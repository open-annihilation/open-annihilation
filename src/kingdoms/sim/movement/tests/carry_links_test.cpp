// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/sim/movement/ground.hpp"
#include "oa/test/check.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <initializer_list>
#include <memory>

namespace {

using oa::kingdoms::KingdomsCarryRecord;
using oa::kingdoms::KingdomsGame;
using oa::kingdoms::KingdomsPlayer;
using oa::kingdoms::KingdomsUnit;
using oa::kingdoms::KingdomsUnitDef;
using oa::kingdoms::oa_ref32;
namespace map = oa::kingdoms::sim::map;
namespace movement = oa::kingdoms::sim::movement;

// clang-format off
// Reference cases, generated: set hjrxhsvrsw, 22 cases. Do not edit by hand.
enum ReceiveCarryBuffer : int8_t { receive_carry_units, receive_carry_game, receive_carry_link, receive_carry_motion, receive_carry_seat, receive_carry_kind, receive_carry_bucket };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ReceiveCarryRef {
    int8_t buffer{};
    int64_t offset{};
};
struct ReceiveCarryCase {
    ReceiveCarryRef message{};
    uint32_t play{};
    ReceiveCarryRef units_motion{};
    ReceiveCarryRef units_bucket{};
    ReceiveCarryRef units_old{};
    ReceiveCarryRef units_head{};
    ReceiveCarryRef units_next{};
    ReceiveCarryRef units_seat{};
    int8_t units_piece{};
    uint32_t units_flags{};
    ReceiveCarryRef units_carrier{};
    ReceiveCarryRef units_target_head{};
    ReceiveCarryRef units_definition{};
    uint32_t units_target_flags{};
    ReceiveCarryRef units_old_head{};
    uint32_t units_old_flags{};
    ReceiveCarryRef units_sibling_next{};
    uint16_t units_slot{};
    uint16_t units_target_slot{};
    int32_t units_position[3]{};
    int32_t units_other_position[3]{};
    uint32_t units_motion_ref{};
    uint32_t units_seat_ref{};
    uint32_t units_kind_ref{};
    ReceiveCarryRef game_pool{};
    uint32_t game_base{};
    ReceiveCarryRef game_end{};
    uint32_t game_first{};
    uint32_t game_second{};
    uint16_t link_child{};
    uint16_t link_parent{};
    int8_t link_piece{};
    uint8_t link_mode{};
    uint8_t link_type{};
    uint32_t motion_speed{};
    uint32_t motion_velocity[3]{};
    uint16_t motion_flags{};
    uint32_t seat_active{};
    uint8_t seat_role{};
    uint32_t kind_flags{};
    ReceiveCarryRef bucket_head{};
    ReceiveCarryRef world{};
    /// Index into receive_carry_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into receive_carry_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr ReceiveCarryCase receive_carry_cases[] = {
    {{receive_carry_link, 0}, 1u, {receive_carry_motion, 0}, {receive_carry_bucket, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {receive_carry_seat, 0}, 11, 16777221u, {-1, 0}, {receive_carry_units, 1248}, {receive_carry_kind, 0}, 16777216u, {-1, 0}, 16777216u, {-1, 0}, 1u, 2u, {11, -33, 99}, {55, -88, 777}, 939625728u, 939625984u, 939626240u, {receive_carry_units, 0}, 939528192u, {receive_carry_units, 1248}, 123u, 456u, 1u, 2u, -1, 254u, 7u, 7u, {1u, 2u, 3u}, 43983u, 1u, 3u, 0u, {receive_carry_units, 312}, {receive_carry_game, 0}, 0, 14, 0, 4},
    {{receive_carry_link, 0}, 1u, {receive_carry_motion, 0}, {receive_carry_bucket, 0}, {receive_carry_units, 936}, {-1, 0}, {receive_carry_units, 1248}, {receive_carry_seat, 0}, 11, 16809989u, {-1, 0}, {-1, 0}, {receive_carry_kind, 0}, 16777216u, {receive_carry_units, 312}, 16777216u, {-1, 0}, 1u, 2u, {11, -33, 99}, {55, -88, 777}, 939625728u, 939625984u, 939626240u, {receive_carry_units, 0}, 939528192u, {receive_carry_units, 1248}, 123u, 456u, 1u, 0u, -1, 253u, 7u, 7u, {1u, 2u, 3u}, 43983u, 1u, 3u, 0u, {receive_carry_units, 1248}, {receive_carry_game, 0}, 14, 14, 4, 3},
    {{receive_carry_link, 0}, 1u, {receive_carry_motion, 0}, {receive_carry_bucket, 0}, {receive_carry_units, 936}, {-1, 0}, {-1, 0}, {receive_carry_seat, 0}, 11, 16809989u, {-1, 0}, {-1, 0}, {receive_carry_kind, 0}, 16777216u, {receive_carry_units, 1248}, 16777216u, {receive_carry_units, 312}, 1u, 2u, {11, -33, 99}, {55, -88, 777}, 939625728u, 939625984u, 939626240u, {receive_carry_units, 0}, 939528192u, {receive_carry_units, 1248}, 123u, 456u, 1u, 2u, 5, 254u, 7u, 7u, {1u, 2u, 3u}, 43983u, 1u, 1u, 0u, {receive_carry_units, 1248}, {receive_carry_game, 0}, 28, 11, 7, 2},
    {{receive_carry_link, 0}, 1u, {receive_carry_motion, 0}, {receive_carry_bucket, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {receive_carry_seat, 0}, 11, 16777221u, {-1, 0}, {receive_carry_units, 1248}, {receive_carry_kind, 0}, 16777216u, {-1, 0}, 16777216u, {-1, 0}, 1u, 2u, {11, -33, 99}, {55, -88, 777}, 939625728u, 939625984u, 939626240u, {receive_carry_units, 0}, 939528192u, {receive_carry_units, 1248}, 123u, 456u, 1u, 2u, -1, 254u, 7u, 7u, {1u, 2u, 3u}, 43983u, 1u, 2u, 512u, {receive_carry_units, 312}, {receive_carry_game, 0}, 39, 14, 9, 1},
    {{receive_carry_link, 0}, 1u, {receive_carry_motion, 0}, {receive_carry_bucket, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {receive_carry_seat, 0}, 11, 16777221u, {-1, 0}, {receive_carry_units, 1248}, {receive_carry_kind, 0}, 16777216u, {-1, 0}, 16777216u, {-1, 0}, 1u, 2u, {11, -33, 99}, {55, -88, 777}, 939625728u, 939625984u, 939626240u, {receive_carry_units, 0}, 939528192u, {receive_carry_units, 1248}, 123u, 456u, 1u, 2u, -1, 254u, 7u, 7u, {1u, 2u, 3u}, 43983u, 0u, 1u, 0u, {receive_carry_units, 312}, {receive_carry_game, 0}, 53, 14, 10, 4},
    {{receive_carry_link, 0}, 1u, {receive_carry_motion, 0}, {receive_carry_bucket, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {receive_carry_seat, 0}, 11, 16777221u, {-1, 0}, {receive_carry_units, 1248}, {receive_carry_kind, 0}, 16777216u, {-1, 0}, 16777216u, {-1, 0}, 1u, 2u, {11, -33, 99}, {55, -88, 777}, 939625728u, 939625984u, 939626240u, {receive_carry_units, 0}, 939528192u, {receive_carry_units, 1248}, 123u, 456u, 1u, 0u, -1, 253u, 7u, 7u, {1u, 2u, 3u}, 43983u, 1u, 3u, 0u, {receive_carry_units, 312}, {receive_carry_game, 0}, 67, 6, 14, 1},
    {{receive_carry_link, 0}, 1u, {receive_carry_motion, 0}, {receive_carry_bucket, 0}, {receive_carry_units, 936}, {-1, 0}, {receive_carry_units, 1248}, {receive_carry_seat, 0}, 11, 16809989u, {-1, 0}, {-1, 0}, {receive_carry_kind, 0}, 16777216u, {receive_carry_units, 312}, 50331648u, {-1, 0}, 1u, 2u, {11, -33, 99}, {55, -88, 777}, 939625728u, 939625984u, 939626240u, {receive_carry_units, 0}, 939528192u, {receive_carry_units, 1248}, 123u, 456u, 1u, 0u, -1, 253u, 7u, 7u, {1u, 2u, 3u}, 43983u, 1u, 3u, 0u, {receive_carry_units, 1248}, {receive_carry_game, 0}, 73, 14, 15, 1},
    {{receive_carry_link, 0}, 256u, {receive_carry_motion, 0}, {receive_carry_bucket, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {receive_carry_seat, 0}, 11, 16777221u, {-1, 0}, {receive_carry_units, 1248}, {receive_carry_kind, 0}, 16777216u, {-1, 0}, 16777216u, {-1, 0}, 1u, 2u, {11, -33, 99}, {55, -88, 777}, 939625728u, 939625984u, 939626240u, {receive_carry_units, 0}, 939528192u, {receive_carry_units, 1248}, 123u, 456u, 1u, 2u, -1, 254u, 7u, 7u, {1u, 2u, 3u}, 43983u, 1u, 3u, 0u, {receive_carry_units, 312}, {receive_carry_game, 0}, 87, 14, 16, 1},
    {{receive_carry_link, 0}, 1u, {receive_carry_motion, 0}, {receive_carry_bucket, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {receive_carry_seat, 0}, 11, 16777221u, {-1, 0}, {receive_carry_units, 1248}, {receive_carry_kind, 0}, 50331648u, {-1, 0}, 16777216u, {-1, 0}, 1u, 2u, {11, -33, 99}, {55, -88, 777}, 939625728u, 939625984u, 939626240u, {receive_carry_units, 0}, 939528192u, {receive_carry_units, 1248}, 123u, 456u, 1u, 2u, -1, 254u, 7u, 7u, {1u, 2u, 3u}, 43983u, 1u, 3u, 0u, {receive_carry_units, 312}, {receive_carry_game, 0}, 101, 14, 17, 1},
    {{receive_carry_link, 0}, 1u, {receive_carry_motion, 0}, {receive_carry_bucket, 0}, {receive_carry_units, 936}, {-1, 0}, {receive_carry_units, 1248}, {receive_carry_seat, 0}, 11, 16809989u, {-1, 0}, {-1, 0}, {receive_carry_kind, 0}, 16777216u, {receive_carry_units, 312}, 16777216u, {-1, 0}, 1u, 2u, {11, -33, 99}, {55, -88, 777}, 939625728u, 939625984u, 939626240u, {receive_carry_units, 0}, 939528192u, {receive_carry_units, 1248}, 123u, 456u, 1u, 0u, -1, 253u, 7u, 7u, {1u, 2u, 3u}, 43983u, 1u, 2u, 0u, {receive_carry_units, 1248}, {receive_carry_game, 0}, 115, 14, 18, 1},
    {{receive_carry_link, 0}, 1u, {receive_carry_motion, 0}, {receive_carry_bucket, 0}, {receive_carry_units, 936}, {-1, 0}, {receive_carry_units, 1248}, {receive_carry_seat, 0}, 11, 16809989u, {-1, 0}, {-1, 0}, {receive_carry_kind, 0}, 0u, {receive_carry_units, 312}, 16777216u, {-1, 0}, 1u, 2u, {11, -33, 99}, {55, -88, 777}, 939625728u, 939625984u, 939626240u, {receive_carry_units, 0}, 939528192u, {receive_carry_units, 1248}, 123u, 456u, 1u, 2u, -1, 254u, 7u, 7u, {1u, 2u, 3u}, 43983u, 1u, 3u, 0u, {receive_carry_units, 1248}, {receive_carry_game, 0}, 129, 14, 19, 3},
    {{receive_carry_link, 0}, 0u, {receive_carry_motion, 0}, {receive_carry_bucket, 0}, {receive_carry_units, 936}, {-1, 0}, {receive_carry_units, 1248}, {receive_carry_seat, 0}, 11, 16809989u, {-1, 0}, {-1, 0}, {receive_carry_kind, 0}, 16777216u, {receive_carry_units, 312}, 16777216u, {-1, 0}, 1u, 2u, {11, -33, 99}, {55, -88, 777}, 939625728u, 939625984u, 939626240u, {receive_carry_units, 0}, 939528192u, {receive_carry_units, 1248}, 123u, 456u, 1u, 5u, -1, 254u, 7u, 7u, {1u, 2u, 3u}, 43983u, 1u, 3u, 0u, {receive_carry_units, 1248}, {receive_carry_game, 0}, 143, 14, 22, 1},
    {{receive_carry_link, 0}, 1u, {receive_carry_motion, 0}, {receive_carry_bucket, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {receive_carry_seat, 0}, 11, 16777221u, {-1, 0}, {receive_carry_units, 1248}, {receive_carry_kind, 0}, 16777216u, {-1, 0}, 16777216u, {-1, 0}, 1u, 2u, {11, -33, 99}, {55, -88, 777}, 939625728u, 939625984u, 939626240u, {receive_carry_units, 0}, 939528192u, {receive_carry_units, 1248}, 123u, 456u, 0u, 2u, -1, 254u, 7u, 7u, {1u, 2u, 3u}, 43983u, 1u, 3u, 0u, {receive_carry_units, 312}, {receive_carry_game, 0}, 157, 0, 23, 0},
    {{receive_carry_link, 0}, 1u, {receive_carry_motion, 0}, {receive_carry_bucket, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {receive_carry_seat, 0}, 11, 16777221u, {-1, 0}, {receive_carry_units, 1248}, {receive_carry_kind, 0}, 16777216u, {-1, 0}, 16777216u, {-1, 0}, 1u, 2u, {11, -33, 99}, {55, -88, 777}, 939625728u, 939625984u, 939626240u, {receive_carry_units, 0}, 939528192u, {receive_carry_units, 1248}, 123u, 456u, 1u, 1u, -1, 254u, 7u, 7u, {1u, 2u, 3u}, 43983u, 1u, 3u, 0u, {receive_carry_units, 312}, {receive_carry_game, 0}, 157, 0, 23, 0},
    {{receive_carry_link, 0}, 1u, {receive_carry_motion, 0}, {receive_carry_bucket, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {receive_carry_seat, 0}, 11, 16777221u, {receive_carry_units, 936}, {receive_carry_units, 1248}, {receive_carry_kind, 0}, 16777216u, {-1, 0}, 16777216u, {-1, 0}, 1u, 2u, {11, -33, 99}, {55, -88, 777}, 939625728u, 939625984u, 939626240u, {receive_carry_units, 0}, 939528192u, {receive_carry_units, 1248}, 123u, 456u, 1u, 2u, -1, 254u, 7u, 7u, {1u, 2u, 3u}, 43983u, 1u, 3u, 0u, {receive_carry_units, 312}, {receive_carry_game, 0}, 157, 0, 23, 0},
    {{receive_carry_link, 0}, 1u, {receive_carry_motion, 0}, {receive_carry_bucket, 0}, {-1, 0}, {receive_carry_units, 1248}, {-1, 0}, {receive_carry_seat, 0}, 11, 16777221u, {-1, 0}, {receive_carry_units, 1248}, {receive_carry_kind, 0}, 16777216u, {-1, 0}, 16777216u, {-1, 0}, 1u, 2u, {11, -33, 99}, {55, -88, 777}, 939625728u, 939625984u, 939626240u, {receive_carry_units, 0}, 939528192u, {receive_carry_units, 1248}, 123u, 456u, 1u, 2u, -1, 254u, 7u, 7u, {1u, 2u, 3u}, 43983u, 1u, 3u, 0u, {receive_carry_units, 312}, {receive_carry_game, 0}, 157, 0, 23, 0},
    {{receive_carry_link, 0}, 1u, {receive_carry_motion, 0}, {receive_carry_bucket, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {receive_carry_seat, 0}, 11, 16777221u, {-1, 0}, {receive_carry_units, 1248}, {receive_carry_kind, 0}, 16777216u, {-1, 0}, 16777216u, {-1, 0}, 1u, 2u, {11, -33, 99}, {55, -88, 777}, 939625728u, 939625984u, 939626240u, {receive_carry_units, 0}, 939528192u, {receive_carry_units, 624}, 123u, 456u, 1u, 2u, -1, 254u, 7u, 7u, {1u, 2u, 3u}, 43983u, 1u, 3u, 0u, {receive_carry_units, 312}, {receive_carry_game, 0}, 157, 14, 23, 4},
    {{receive_carry_link, 0}, 1u, {receive_carry_motion, 0}, {receive_carry_bucket, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {receive_carry_seat, 0}, 11, 16777221u, {-1, 0}, {receive_carry_units, 1248}, {receive_carry_kind, 0}, 16777216u, {-1, 0}, 16777216u, {-1, 0}, 1u, 2u, {11, -33, 99}, {55, -88, 777}, 939625728u, 939625984u, 939626240u, {receive_carry_units, 0}, 939528192u, {receive_carry_units, 312}, 123u, 456u, 1u, 2u, -1, 254u, 7u, 7u, {1u, 2u, 3u}, 43983u, 1u, 3u, 0u, {receive_carry_units, 312}, {receive_carry_game, 0}, 171, 6, 27, 1},
    {{receive_carry_link, 0}, 1u, {receive_carry_motion, 0}, {receive_carry_bucket, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {receive_carry_seat, 0}, 11, 16777221u, {-1, 0}, {receive_carry_units, 1248}, {receive_carry_kind, 0}, 16777216u, {-1, 0}, 16777216u, {-1, 0}, 1u, 2u, {11, -33, 99}, {55, -88, 777}, 939625728u, 939625984u, 939626240u, {receive_carry_units, 0}, 939528192u, {receive_carry_units, 1248}, 123u, 456u, 5u, 2u, -1, 254u, 7u, 7u, {1u, 2u, 3u}, 43983u, 1u, 3u, 0u, {receive_carry_units, 312}, {receive_carry_game, 0}, 177, 0, 28, 0},
    {{receive_carry_link, 0}, 1u, {receive_carry_motion, 0}, {receive_carry_bucket, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {receive_carry_seat, 0}, 11, 0u, {-1, 0}, {receive_carry_units, 1248}, {receive_carry_kind, 0}, 16777216u, {-1, 0}, 16777216u, {-1, 0}, 1u, 2u, {11, -33, 99}, {55, -88, 777}, 939625728u, 939625984u, 939626240u, {receive_carry_units, 0}, 939528192u, {receive_carry_units, 1248}, 123u, 456u, 1u, 2u, -1, 254u, 7u, 7u, {1u, 2u, 3u}, 43983u, 1u, 3u, 0u, {receive_carry_units, 312}, {receive_carry_game, 0}, 177, 0, 28, 0},
    {{receive_carry_link, 0}, 1u, {receive_carry_motion, 0}, {receive_carry_bucket, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {receive_carry_seat, 0}, 11, 50331648u, {-1, 0}, {receive_carry_units, 1248}, {receive_carry_kind, 0}, 16777216u, {-1, 0}, 16777216u, {-1, 0}, 1u, 2u, {11, -33, 99}, {55, -88, 777}, 939625728u, 939625984u, 939626240u, {receive_carry_units, 0}, 939528192u, {receive_carry_units, 1248}, 123u, 456u, 1u, 2u, -1, 254u, 7u, 7u, {1u, 2u, 3u}, 43983u, 1u, 3u, 0u, {receive_carry_units, 312}, {receive_carry_game, 0}, 177, 0, 28, 0},
    {{receive_carry_link, 0}, 0u, {receive_carry_motion, 0}, {receive_carry_bucket, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {receive_carry_seat, 0}, 11, 16777221u, {-1, 0}, {receive_carry_units, 1248}, {receive_carry_kind, 0}, 16777216u, {-1, 0}, 16777216u, {-1, 0}, 1u, 2u, {11, -33, 99}, {55, -88, 777}, 939625728u, 939625984u, 939626240u, {receive_carry_units, 0}, 939528192u, {receive_carry_units, 1248}, 123u, 456u, 1u, 2u, -1, 254u, 7u, 7u, {1u, 2u, 3u}, 43983u, 1u, 2u, 0u, {receive_carry_units, 312}, {receive_carry_game, 0}, 177, 14, 28, 2},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ReceiveCarryChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr ReceiveCarryChange receive_carry_changes[] = {
    {receive_carry_units, 480, 0x70},
    {receive_carry_units, 481, 0x12},
    {receive_carry_units, 483, 0x38},
    {receive_carry_units, 488, 0xe0},
    {receive_carry_units, 489, 0x14},
    {receive_carry_units, 491, 0x38},
    {receive_carry_units, 586, 0xff},
    {receive_carry_units, 617, 0x80},
    {receive_carry_units, 796, 0x38},
    {receive_carry_units, 797, 0x11},
    {receive_carry_motion, 54, 0xce},
    {receive_carry_bucket, 6, 0x00},
    {receive_carry_bucket, 7, 0x00},
    {receive_carry_bucket, 9, 0x00},
    {receive_carry_units, 480, 0x00},
    {receive_carry_units, 481, 0x00},
    {receive_carry_units, 483, 0x00},
    {receive_carry_units, 586, 0xff},
    {receive_carry_units, 617, 0x00},
    {receive_carry_units, 1108, 0xe0},
    {receive_carry_units, 1109, 0x14},
    {receive_carry_motion, 8, 0x00},
    {receive_carry_motion, 12, 0x00},
    {receive_carry_motion, 16, 0x00},
    {receive_carry_motion, 32, 0x00},
    {receive_carry_motion, 54, 0xcd},
    {receive_carry_bucket, 6, 0x38},
    {receive_carry_bucket, 7, 0x11},
    {receive_carry_units, 480, 0x70},
    {receive_carry_units, 481, 0x12},
    {receive_carry_units, 586, 0x05},
    {receive_carry_units, 617, 0x00},
    {receive_carry_units, 796, 0x38},
    {receive_carry_units, 797, 0x11},
    {receive_carry_units, 799, 0x38},
    {receive_carry_units, 1424, 0x00},
    {receive_carry_units, 1425, 0x00},
    {receive_carry_units, 1427, 0x00},
    {receive_carry_motion, 54, 0xce},
    {receive_carry_units, 480, 0x70},
    {receive_carry_units, 481, 0x12},
    {receive_carry_units, 483, 0x38},
    {receive_carry_units, 488, 0xe0},
    {receive_carry_units, 489, 0x14},
    {receive_carry_units, 491, 0x38},
    {receive_carry_units, 586, 0xff},
    {receive_carry_units, 617, 0x80},
    {receive_carry_units, 796, 0x38},
    {receive_carry_units, 797, 0x11},
    {receive_carry_motion, 54, 0xce},
    {receive_carry_bucket, 6, 0x00},
    {receive_carry_bucket, 7, 0x00},
    {receive_carry_bucket, 9, 0x00},
    {receive_carry_units, 480, 0x70},
    {receive_carry_units, 481, 0x12},
    {receive_carry_units, 483, 0x38},
    {receive_carry_units, 488, 0xe0},
    {receive_carry_units, 489, 0x14},
    {receive_carry_units, 491, 0x38},
    {receive_carry_units, 586, 0xff},
    {receive_carry_units, 617, 0x80},
    {receive_carry_units, 796, 0x38},
    {receive_carry_units, 797, 0x11},
    {receive_carry_motion, 54, 0xce},
    {receive_carry_bucket, 6, 0x00},
    {receive_carry_bucket, 7, 0x00},
    {receive_carry_bucket, 9, 0x00},
    {receive_carry_units, 586, 0xff},
    {receive_carry_motion, 8, 0x00},
    {receive_carry_motion, 12, 0x00},
    {receive_carry_motion, 16, 0x00},
    {receive_carry_motion, 32, 0x00},
    {receive_carry_motion, 54, 0xcd},
    {receive_carry_units, 480, 0x00},
    {receive_carry_units, 481, 0x00},
    {receive_carry_units, 483, 0x00},
    {receive_carry_units, 586, 0xff},
    {receive_carry_units, 617, 0x00},
    {receive_carry_units, 1108, 0xe0},
    {receive_carry_units, 1109, 0x14},
    {receive_carry_motion, 8, 0x00},
    {receive_carry_motion, 12, 0x00},
    {receive_carry_motion, 16, 0x00},
    {receive_carry_motion, 32, 0x00},
    {receive_carry_motion, 54, 0xcd},
    {receive_carry_bucket, 6, 0x38},
    {receive_carry_bucket, 7, 0x11},
    {receive_carry_units, 480, 0x70},
    {receive_carry_units, 481, 0x12},
    {receive_carry_units, 483, 0x38},
    {receive_carry_units, 488, 0xe0},
    {receive_carry_units, 489, 0x14},
    {receive_carry_units, 491, 0x38},
    {receive_carry_units, 586, 0xff},
    {receive_carry_units, 617, 0x80},
    {receive_carry_units, 796, 0x38},
    {receive_carry_units, 797, 0x11},
    {receive_carry_motion, 54, 0xce},
    {receive_carry_bucket, 6, 0x00},
    {receive_carry_bucket, 7, 0x00},
    {receive_carry_bucket, 9, 0x00},
    {receive_carry_units, 480, 0x70},
    {receive_carry_units, 481, 0x12},
    {receive_carry_units, 483, 0x38},
    {receive_carry_units, 488, 0xe0},
    {receive_carry_units, 489, 0x14},
    {receive_carry_units, 491, 0x38},
    {receive_carry_units, 586, 0xff},
    {receive_carry_units, 617, 0x80},
    {receive_carry_units, 796, 0x38},
    {receive_carry_units, 797, 0x11},
    {receive_carry_motion, 54, 0xce},
    {receive_carry_bucket, 6, 0x00},
    {receive_carry_bucket, 7, 0x00},
    {receive_carry_bucket, 9, 0x00},
    {receive_carry_units, 480, 0x00},
    {receive_carry_units, 481, 0x00},
    {receive_carry_units, 483, 0x00},
    {receive_carry_units, 586, 0xff},
    {receive_carry_units, 617, 0x00},
    {receive_carry_units, 1108, 0xe0},
    {receive_carry_units, 1109, 0x14},
    {receive_carry_motion, 8, 0x00},
    {receive_carry_motion, 12, 0x00},
    {receive_carry_motion, 16, 0x00},
    {receive_carry_motion, 32, 0x00},
    {receive_carry_motion, 54, 0xcd},
    {receive_carry_bucket, 6, 0x38},
    {receive_carry_bucket, 7, 0x11},
    {receive_carry_units, 480, 0x00},
    {receive_carry_units, 481, 0x00},
    {receive_carry_units, 483, 0x00},
    {receive_carry_units, 586, 0xff},
    {receive_carry_units, 617, 0x00},
    {receive_carry_units, 1108, 0xe0},
    {receive_carry_units, 1109, 0x14},
    {receive_carry_motion, 8, 0x00},
    {receive_carry_motion, 12, 0x00},
    {receive_carry_motion, 16, 0x00},
    {receive_carry_motion, 32, 0x00},
    {receive_carry_motion, 54, 0xce},
    {receive_carry_bucket, 6, 0x38},
    {receive_carry_bucket, 7, 0x11},
    {receive_carry_units, 480, 0x00},
    {receive_carry_units, 481, 0x00},
    {receive_carry_units, 483, 0x00},
    {receive_carry_units, 586, 0xff},
    {receive_carry_units, 617, 0x00},
    {receive_carry_units, 1108, 0xe0},
    {receive_carry_units, 1109, 0x14},
    {receive_carry_motion, 8, 0x00},
    {receive_carry_motion, 12, 0x00},
    {receive_carry_motion, 16, 0x00},
    {receive_carry_motion, 32, 0x00},
    {receive_carry_motion, 54, 0xce},
    {receive_carry_bucket, 6, 0x38},
    {receive_carry_bucket, 7, 0x11},
    {receive_carry_units, 480, 0x70},
    {receive_carry_units, 481, 0x12},
    {receive_carry_units, 483, 0x38},
    {receive_carry_units, 488, 0xe0},
    {receive_carry_units, 489, 0x14},
    {receive_carry_units, 491, 0x38},
    {receive_carry_units, 586, 0xff},
    {receive_carry_units, 617, 0x80},
    {receive_carry_units, 796, 0x38},
    {receive_carry_units, 797, 0x11},
    {receive_carry_motion, 54, 0xce},
    {receive_carry_bucket, 6, 0x00},
    {receive_carry_bucket, 7, 0x00},
    {receive_carry_bucket, 9, 0x00},
    {receive_carry_units, 586, 0xff},
    {receive_carry_motion, 8, 0x00},
    {receive_carry_motion, 12, 0x00},
    {receive_carry_motion, 16, 0x00},
    {receive_carry_motion, 32, 0x00},
    {receive_carry_motion, 54, 0xce},
    {receive_carry_units, 480, 0x70},
    {receive_carry_units, 481, 0x12},
    {receive_carry_units, 483, 0x38},
    {receive_carry_units, 488, 0xe0},
    {receive_carry_units, 489, 0x14},
    {receive_carry_units, 491, 0x38},
    {receive_carry_units, 586, 0xff},
    {receive_carry_units, 617, 0x80},
    {receive_carry_units, 796, 0x38},
    {receive_carry_units, 797, 0x11},
    {receive_carry_motion, 54, 0xce},
    {receive_carry_bucket, 6, 0x00},
    {receive_carry_bucket, 7, 0x00},
    {receive_carry_bucket, 9, 0x00},
};
enum ReceiveCarryCalled : uint8_t { receive_carry_calls_sound, receive_carry_calls_effect, receive_carry_calls_orders, receive_carry_calls_refresh };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ReceiveCarryCall {
    ReceiveCarryCalled called{};
    uint8_t argument_count{};
    ReceiveCarryRef arguments[3]{};
    ReceiveCarryRef result{};
};
inline constexpr ReceiveCarryCall receive_carry_calls[] = {
    {receive_carry_calls_sound, 3, {{-3, 0}, {-1, 4}, {receive_carry_units, 416}}, {-1, 0}},
    {receive_carry_calls_effect, 2, {{receive_carry_units, 416}, {-1, 123}}, {-1, 0}},
    {receive_carry_calls_effect, 2, {{receive_carry_units, 728}, {-1, 456}}, {-1, 0}},
    {receive_carry_calls_refresh, 1, {{receive_carry_units, 312}}, {-1, 0}},
    {receive_carry_calls_sound, 3, {{-3, 0}, {-1, 4}, {receive_carry_units, 416}}, {-1, 0}},
    {receive_carry_calls_effect, 2, {{receive_carry_units, 416}, {-1, 123}}, {-1, 0}},
    {receive_carry_calls_refresh, 1, {{receive_carry_units, 312}}, {-1, 0}},
    {receive_carry_calls_orders, 1, {{receive_carry_units, 312}}, {-1, 0}},
    {receive_carry_calls_refresh, 1, {{receive_carry_units, 312}}, {-1, 0}},
    {receive_carry_calls_refresh, 1, {{receive_carry_units, 312}}, {-1, 0}},
    {receive_carry_calls_sound, 3, {{-3, 0}, {-1, 4}, {receive_carry_units, 416}}, {-1, 0}},
    {receive_carry_calls_effect, 2, {{receive_carry_units, 416}, {-1, 123}}, {-1, 0}},
    {receive_carry_calls_effect, 2, {{receive_carry_units, 728}, {-1, 456}}, {-1, 0}},
    {receive_carry_calls_refresh, 1, {{receive_carry_units, 312}}, {-1, 0}},
    {receive_carry_calls_refresh, 1, {{receive_carry_units, 312}}, {-1, 0}},
    {receive_carry_calls_refresh, 1, {{receive_carry_units, 312}}, {-1, 0}},
    {receive_carry_calls_refresh, 1, {{receive_carry_units, 312}}, {-1, 0}},
    {receive_carry_calls_refresh, 1, {{receive_carry_units, 312}}, {-1, 0}},
    {receive_carry_calls_refresh, 1, {{receive_carry_units, 312}}, {-1, 0}},
    {receive_carry_calls_sound, 3, {{-3, 0}, {-1, 4}, {receive_carry_units, 416}}, {-1, 0}},
    {receive_carry_calls_effect, 2, {{receive_carry_units, 416}, {-1, 123}}, {-1, 0}},
    {receive_carry_calls_refresh, 1, {{receive_carry_units, 312}}, {-1, 0}},
    {receive_carry_calls_refresh, 1, {{receive_carry_units, 312}}, {-1, 0}},
    {receive_carry_calls_sound, 3, {{-3, 0}, {-1, 4}, {receive_carry_units, 416}}, {-1, 0}},
    {receive_carry_calls_effect, 2, {{receive_carry_units, 416}, {-1, 123}}, {-1, 0}},
    {receive_carry_calls_effect, 2, {{receive_carry_units, 728}, {-1, 456}}, {-1, 0}},
    {receive_carry_calls_refresh, 1, {{receive_carry_units, 312}}, {-1, 0}},
    {receive_carry_calls_refresh, 1, {{receive_carry_units, 312}}, {-1, 0}},
    {receive_carry_calls_orders, 1, {{receive_carry_units, 312}}, {-1, 0}},
    {receive_carry_calls_refresh, 1, {{receive_carry_units, 312}}, {-1, 0}},
};
// End of reference cases hjrxhsvrsw.
// Reference cases, generated: set yywpksjhzt, 19 cases. Do not edit by hand.
enum SendCarryBuffer : int8_t { send_carry_units, send_carry_game, send_carry_motion, send_carry_seat, send_carry_kind, send_carry_bucket };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SendCarryRef {
    int8_t buffer{};
    int64_t offset{};
};
struct SendCarryCase {
    SendCarryRef child{};
    SendCarryRef parent{};
    int32_t piece{};
    int32_t mode{};
    uint32_t play{};
    SendCarryRef units_motion{};
    SendCarryRef units_bucket{};
    SendCarryRef units_old{};
    SendCarryRef units_head{};
    SendCarryRef units_next{};
    SendCarryRef units_seat{};
    int8_t units_piece{};
    uint32_t units_flags{};
    SendCarryRef units_carrier{};
    SendCarryRef units_target_head{};
    SendCarryRef units_definition{};
    uint32_t units_target_flags{};
    SendCarryRef units_old_head{};
    uint32_t units_old_flags{};
    SendCarryRef units_sibling_next{};
    uint16_t units_slot{};
    uint16_t units_target_slot{};
    int32_t units_position[3]{};
    int32_t units_other_position[3]{};
    uint32_t units_motion_ref{};
    uint32_t units_seat_ref{};
    uint32_t units_kind_ref{};
    SendCarryRef game_pool{};
    uint32_t game_base{};
    SendCarryRef game_end{};
    uint32_t game_first{};
    uint32_t game_second{};
    uint32_t motion_speed{};
    uint32_t motion_velocity[3]{};
    uint16_t motion_flags{};
    uint32_t seat_active{};
    uint8_t seat_role{};
    uint32_t kind_flags{};
    SendCarryRef bucket_head{};
    SendCarryRef world{};
    /// Index into send_carry_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into send_carry_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr SendCarryCase send_carry_cases[] = {
    {{send_carry_units, 312}, {send_carry_units, 624}, -1, 254, 1u, {send_carry_motion, 0}, {send_carry_bucket, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {send_carry_seat, 0}, 11, 16777221u, {-1, 0}, {send_carry_units, 1248}, {send_carry_kind, 0}, 16777216u, {-1, 0}, 16777216u, {-1, 0}, 1u, 2u, {11, -33, 99}, {55, -88, 777}, 939625472u, 939625728u, 939625984u, {send_carry_units, 0}, 939528192u, {send_carry_units, 1248}, 123u, 456u, 7u, {1u, 2u, 3u}, 43983u, 1u, 3u, 0u, {send_carry_units, 312}, {send_carry_game, 0}, 0, 14, 0, 6},
    {{send_carry_units, 312}, {-1, 0}, -1, 253, 1u, {send_carry_motion, 0}, {send_carry_bucket, 0}, {send_carry_units, 936}, {-1, 0}, {send_carry_units, 1248}, {send_carry_seat, 0}, 11, 16809989u, {-1, 0}, {-1, 0}, {send_carry_kind, 0}, 16777216u, {send_carry_units, 312}, 16777216u, {-1, 0}, 1u, 2u, {11, -33, 99}, {55, -88, 777}, 939625472u, 939625728u, 939625984u, {send_carry_units, 0}, 939528192u, {send_carry_units, 1248}, 123u, 456u, 7u, {1u, 2u, 3u}, 43983u, 1u, 3u, 0u, {send_carry_units, 1248}, {send_carry_game, 0}, 14, 14, 6, 5},
    {{send_carry_units, 312}, {send_carry_units, 624}, 5, 254, 1u, {send_carry_motion, 0}, {send_carry_bucket, 0}, {send_carry_units, 936}, {-1, 0}, {-1, 0}, {send_carry_seat, 0}, 11, 16809989u, {-1, 0}, {-1, 0}, {send_carry_kind, 0}, 16777216u, {send_carry_units, 1248}, 16777216u, {send_carry_units, 312}, 1u, 2u, {11, -33, 99}, {55, -88, 777}, 939625472u, 939625728u, 939625984u, {send_carry_units, 0}, 939528192u, {send_carry_units, 1248}, 123u, 456u, 7u, {1u, 2u, 3u}, 43983u, 1u, 1u, 0u, {send_carry_units, 1248}, {send_carry_game, 0}, 28, 11, 11, 4},
    {{send_carry_units, 312}, {send_carry_units, 624}, -1, 254, 1u, {send_carry_motion, 0}, {send_carry_bucket, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {send_carry_seat, 0}, 11, 16777221u, {-1, 0}, {send_carry_units, 1248}, {send_carry_kind, 0}, 16777216u, {-1, 0}, 16777216u, {-1, 0}, 1u, 2u, {11, -33, 99}, {55, -88, 777}, 939625472u, 939625728u, 939625984u, {send_carry_units, 0}, 939528192u, {send_carry_units, 1248}, 123u, 456u, 7u, {1u, 2u, 3u}, 43983u, 1u, 2u, 512u, {send_carry_units, 312}, {send_carry_game, 0}, 39, 14, 15, 3},
    {{send_carry_units, 312}, {send_carry_units, 624}, -1, 254, 1u, {send_carry_motion, 0}, {send_carry_bucket, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {send_carry_seat, 0}, 11, 16777221u, {-1, 0}, {send_carry_units, 1248}, {send_carry_kind, 0}, 16777216u, {-1, 0}, 16777216u, {-1, 0}, 1u, 2u, {11, -33, 99}, {55, -88, 777}, 939625472u, 939625728u, 939625984u, {send_carry_units, 0}, 939528192u, {send_carry_units, 1248}, 123u, 456u, 7u, {1u, 2u, 3u}, 43983u, 0u, 1u, 0u, {send_carry_units, 312}, {send_carry_game, 0}, 53, 14, 18, 6},
    {{send_carry_units, 312}, {-1, 0}, -1, 253, 0u, {send_carry_motion, 0}, {send_carry_bucket, 0}, {send_carry_units, 936}, {-1, 0}, {send_carry_units, 1248}, {send_carry_seat, 0}, 11, 16809989u, {-1, 0}, {-1, 0}, {send_carry_kind, 0}, 16777216u, {send_carry_units, 312}, 50331648u, {-1, 0}, 1u, 2u, {11, -33, 99}, {55, -88, 777}, 939625472u, 939625728u, 939625984u, {send_carry_units, 0}, 939528192u, {send_carry_units, 1248}, 123u, 456u, 7u, {1u, 2u, 3u}, 43983u, 1u, 3u, 0u, {send_carry_units, 1248}, {send_carry_game, 0}, 67, 14, 24, 3},
    {{send_carry_units, 312}, {send_carry_units, 624}, -1, 254, 256u, {send_carry_motion, 0}, {send_carry_bucket, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {send_carry_seat, 0}, 11, 16777221u, {-1, 0}, {send_carry_units, 1248}, {send_carry_kind, 0}, 16777216u, {-1, 0}, 16777216u, {-1, 0}, 1u, 2u, {11, -33, 99}, {55, -88, 777}, 939625472u, 939625728u, 939625984u, {send_carry_units, 0}, 939528192u, {send_carry_units, 1248}, 123u, 456u, 7u, {1u, 2u, 3u}, 43983u, 1u, 3u, 0u, {send_carry_units, 312}, {send_carry_game, 0}, 81, 14, 27, 3},
    {{send_carry_units, 312}, {send_carry_units, 624}, -1, 254, 1u, {send_carry_motion, 0}, {send_carry_bucket, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {send_carry_seat, 0}, 11, 16777221u, {-1, 0}, {send_carry_units, 1248}, {send_carry_kind, 0}, 50331648u, {-1, 0}, 16777216u, {-1, 0}, 1u, 2u, {11, -33, 99}, {55, -88, 777}, 939625472u, 939625728u, 939625984u, {send_carry_units, 0}, 939528192u, {send_carry_units, 1248}, 123u, 456u, 7u, {1u, 2u, 3u}, 43983u, 1u, 3u, 0u, {send_carry_units, 312}, {send_carry_game, 0}, 95, 14, 30, 3},
    {{send_carry_units, 312}, {-1, 0}, -1, 253, 1u, {send_carry_motion, 0}, {send_carry_bucket, 0}, {send_carry_units, 936}, {-1, 0}, {send_carry_units, 1248}, {send_carry_seat, 0}, 11, 16809989u, {-1, 0}, {-1, 0}, {send_carry_kind, 0}, 16777216u, {send_carry_units, 312}, 16777216u, {-1, 0}, 1u, 2u, {11, -33, 99}, {55, -88, 777}, 939625472u, 939625728u, 939625984u, {send_carry_units, 0}, 939528192u, {send_carry_units, 1248}, 123u, 456u, 7u, {1u, 2u, 3u}, 43983u, 1u, 2u, 0u, {send_carry_units, 1248}, {send_carry_game, 0}, 109, 14, 33, 3},
    {{send_carry_units, 312}, {send_carry_units, 624}, -1, 254, 1u, {send_carry_motion, 0}, {send_carry_bucket, 0}, {send_carry_units, 936}, {-1, 0}, {send_carry_units, 1248}, {send_carry_seat, 0}, 11, 16809989u, {-1, 0}, {-1, 0}, {send_carry_kind, 0}, 0u, {send_carry_units, 312}, 16777216u, {-1, 0}, 1u, 2u, {11, -33, 99}, {55, -88, 777}, 939625472u, 939625728u, 939625984u, {send_carry_units, 0}, 939528192u, {send_carry_units, 1248}, 123u, 456u, 7u, {1u, 2u, 3u}, 43983u, 1u, 3u, 0u, {send_carry_units, 1248}, {send_carry_game, 0}, 123, 0, 36, 0},
    {{send_carry_units, 312}, {send_carry_units, 624}, 275, 509, 257u, {send_carry_motion, 0}, {send_carry_bucket, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {send_carry_seat, 0}, 11, 16777221u, {-1, 0}, {send_carry_units, 1248}, {send_carry_kind, 0}, 16777216u, {-1, 0}, 16777216u, {-1, 0}, 321u, 512u, {11, -33, 99}, {55, -88, 777}, 939625472u, 939625728u, 939625984u, {send_carry_units, 0}, 939528192u, {send_carry_units, 1248}, 123u, 456u, 7u, {1u, 2u, 3u}, 43983u, 1u, 3u, 0u, {send_carry_units, 312}, {send_carry_game, 0}, 123, 0, 36, 2},
    {{send_carry_units, 312}, {send_carry_units, 312}, -1, 254, 1u, {send_carry_motion, 0}, {send_carry_bucket, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {send_carry_seat, 0}, 11, 16777221u, {-1, 0}, {send_carry_units, 1248}, {send_carry_kind, 0}, 16777216u, {-1, 0}, 16777216u, {-1, 0}, 1u, 2u, {11, -33, 99}, {55, -88, 777}, 939625472u, 939625728u, 939625984u, {send_carry_units, 0}, 939528192u, {send_carry_units, 1248}, 123u, 456u, 7u, {1u, 2u, 3u}, 43983u, 1u, 3u, 0u, {send_carry_units, 312}, {send_carry_game, 0}, 123, 0, 38, 0},
    {{send_carry_units, 312}, {send_carry_units, 624}, -1, 254, 1u, {send_carry_motion, 0}, {send_carry_bucket, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {send_carry_seat, 0}, 11, 16777221u, {send_carry_units, 936}, {send_carry_units, 1248}, {send_carry_kind, 0}, 16777216u, {-1, 0}, 16777216u, {-1, 0}, 1u, 2u, {11, -33, 99}, {55, -88, 777}, 939625472u, 939625728u, 939625984u, {send_carry_units, 0}, 939528192u, {send_carry_units, 1248}, 123u, 456u, 7u, {1u, 2u, 3u}, 43983u, 1u, 3u, 0u, {send_carry_units, 312}, {send_carry_game, 0}, 123, 0, 38, 0},
    {{send_carry_units, 312}, {send_carry_units, 624}, -1, 254, 1u, {send_carry_motion, 0}, {send_carry_bucket, 0}, {-1, 0}, {send_carry_units, 1248}, {-1, 0}, {send_carry_seat, 0}, 11, 16777221u, {-1, 0}, {send_carry_units, 1248}, {send_carry_kind, 0}, 16777216u, {-1, 0}, 16777216u, {-1, 0}, 1u, 2u, {11, -33, 99}, {55, -88, 777}, 939625472u, 939625728u, 939625984u, {send_carry_units, 0}, 939528192u, {send_carry_units, 1248}, 123u, 456u, 7u, {1u, 2u, 3u}, 43983u, 1u, 3u, 0u, {send_carry_units, 312}, {send_carry_game, 0}, 123, 0, 38, 0},
    {{send_carry_units, 312}, {send_carry_units, 624}, -1, 254, 1u, {send_carry_motion, 0}, {send_carry_bucket, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {send_carry_seat, 0}, 11, 16777221u, {-1, 0}, {send_carry_units, 1248}, {send_carry_kind, 0}, 16777216u, {-1, 0}, 16777216u, {-1, 0}, 1u, 2u, {11, -33, 99}, {55, -88, 777}, 939625472u, 939625728u, 939625984u, {send_carry_units, 0}, 939528192u, {send_carry_units, 624}, 123u, 456u, 7u, {1u, 2u, 3u}, 43983u, 1u, 3u, 0u, {send_carry_units, 312}, {send_carry_game, 0}, 123, 14, 38, 6},
    {{send_carry_units, 312}, {send_carry_units, 624}, -1, 254, 1u, {send_carry_motion, 0}, {send_carry_bucket, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {send_carry_seat, 0}, 11, 0u, {-1, 0}, {send_carry_units, 1248}, {send_carry_kind, 0}, 16777216u, {-1, 0}, 16777216u, {-1, 0}, 1u, 2u, {11, -33, 99}, {55, -88, 777}, 939625472u, 939625728u, 939625984u, {send_carry_units, 0}, 939528192u, {send_carry_units, 1248}, 123u, 456u, 7u, {1u, 2u, 3u}, 43983u, 1u, 3u, 0u, {send_carry_units, 312}, {send_carry_game, 0}, 137, 0, 44, 0},
    {{send_carry_units, 312}, {send_carry_units, 624}, -1, 254, 1u, {send_carry_motion, 0}, {send_carry_bucket, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {send_carry_seat, 0}, 11, 50331648u, {-1, 0}, {send_carry_units, 1248}, {send_carry_kind, 0}, 16777216u, {-1, 0}, 16777216u, {-1, 0}, 1u, 2u, {11, -33, 99}, {55, -88, 777}, 939625472u, 939625728u, 939625984u, {send_carry_units, 0}, 939528192u, {send_carry_units, 1248}, 123u, 456u, 7u, {1u, 2u, 3u}, 43983u, 1u, 3u, 0u, {send_carry_units, 312}, {send_carry_game, 0}, 137, 0, 44, 0},
    {{send_carry_units, 312}, {send_carry_units, 624}, -1, 254, 0u, {send_carry_motion, 0}, {send_carry_bucket, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {send_carry_seat, 0}, 11, 16777221u, {-1, 0}, {send_carry_units, 1248}, {send_carry_kind, 0}, 16777216u, {-1, 0}, 16777216u, {-1, 0}, 1u, 2u, {11, -33, 99}, {55, -88, 777}, 939625472u, 939625728u, 939625984u, {send_carry_units, 0}, 939528192u, {send_carry_units, 1248}, 123u, 456u, 7u, {1u, 2u, 3u}, 43983u, 1u, 2u, 0u, {send_carry_units, 312}, {send_carry_game, 0}, 137, 14, 44, 4},
    {{send_carry_units, 312}, {send_carry_units, 624}, -1, 254, 1u, {send_carry_motion, 0}, {send_carry_bucket, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {send_carry_seat, 0}, 11, 16777221u, {-1, 0}, {send_carry_units, 1248}, {send_carry_kind, 0}, 16777216u, {-1, 0}, 16777216u, {-1, 0}, 1u, 2u, {11, -33, 99}, {55, -88, 777}, 939625472u, 939625728u, 939625984u, {send_carry_units, 0}, 939528192u, {send_carry_units, 1248}, 123u, 456u, 7u, {1u, 2u, 3u}, 43983u, 1u, 3u, 0u, {send_carry_units, 312}, {send_carry_game, 0}, 151, 2, 48, 2},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SendCarryChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr SendCarryChange send_carry_changes[] = {
    {send_carry_units, 480, 0x70},
    {send_carry_units, 481, 0x12},
    {send_carry_units, 483, 0x38},
    {send_carry_units, 488, 0xe0},
    {send_carry_units, 489, 0x14},
    {send_carry_units, 491, 0x38},
    {send_carry_units, 586, 0xff},
    {send_carry_units, 617, 0x80},
    {send_carry_units, 796, 0x38},
    {send_carry_units, 797, 0x11},
    {send_carry_motion, 54, 0xce},
    {send_carry_bucket, 6, 0x00},
    {send_carry_bucket, 7, 0x00},
    {send_carry_bucket, 9, 0x00},
    {send_carry_units, 480, 0x00},
    {send_carry_units, 481, 0x00},
    {send_carry_units, 483, 0x00},
    {send_carry_units, 586, 0xff},
    {send_carry_units, 617, 0x00},
    {send_carry_units, 1108, 0xe0},
    {send_carry_units, 1109, 0x14},
    {send_carry_motion, 8, 0x00},
    {send_carry_motion, 12, 0x00},
    {send_carry_motion, 16, 0x00},
    {send_carry_motion, 32, 0x00},
    {send_carry_motion, 54, 0xcd},
    {send_carry_bucket, 6, 0x38},
    {send_carry_bucket, 7, 0x11},
    {send_carry_units, 480, 0x70},
    {send_carry_units, 481, 0x12},
    {send_carry_units, 586, 0x05},
    {send_carry_units, 617, 0x00},
    {send_carry_units, 796, 0x38},
    {send_carry_units, 797, 0x11},
    {send_carry_units, 799, 0x38},
    {send_carry_units, 1424, 0x00},
    {send_carry_units, 1425, 0x00},
    {send_carry_units, 1427, 0x00},
    {send_carry_motion, 54, 0xce},
    {send_carry_units, 480, 0x70},
    {send_carry_units, 481, 0x12},
    {send_carry_units, 483, 0x38},
    {send_carry_units, 488, 0xe0},
    {send_carry_units, 489, 0x14},
    {send_carry_units, 491, 0x38},
    {send_carry_units, 586, 0xff},
    {send_carry_units, 617, 0x80},
    {send_carry_units, 796, 0x38},
    {send_carry_units, 797, 0x11},
    {send_carry_motion, 54, 0xce},
    {send_carry_bucket, 6, 0x00},
    {send_carry_bucket, 7, 0x00},
    {send_carry_bucket, 9, 0x00},
    {send_carry_units, 480, 0x70},
    {send_carry_units, 481, 0x12},
    {send_carry_units, 483, 0x38},
    {send_carry_units, 488, 0xe0},
    {send_carry_units, 489, 0x14},
    {send_carry_units, 491, 0x38},
    {send_carry_units, 586, 0xff},
    {send_carry_units, 617, 0x80},
    {send_carry_units, 796, 0x38},
    {send_carry_units, 797, 0x11},
    {send_carry_motion, 54, 0xce},
    {send_carry_bucket, 6, 0x00},
    {send_carry_bucket, 7, 0x00},
    {send_carry_bucket, 9, 0x00},
    {send_carry_units, 480, 0x00},
    {send_carry_units, 481, 0x00},
    {send_carry_units, 483, 0x00},
    {send_carry_units, 586, 0xff},
    {send_carry_units, 617, 0x00},
    {send_carry_units, 1108, 0xe0},
    {send_carry_units, 1109, 0x14},
    {send_carry_motion, 8, 0x00},
    {send_carry_motion, 12, 0x00},
    {send_carry_motion, 16, 0x00},
    {send_carry_motion, 32, 0x00},
    {send_carry_motion, 54, 0xcd},
    {send_carry_bucket, 6, 0x38},
    {send_carry_bucket, 7, 0x11},
    {send_carry_units, 480, 0x70},
    {send_carry_units, 481, 0x12},
    {send_carry_units, 483, 0x38},
    {send_carry_units, 488, 0xe0},
    {send_carry_units, 489, 0x14},
    {send_carry_units, 491, 0x38},
    {send_carry_units, 586, 0xff},
    {send_carry_units, 617, 0x80},
    {send_carry_units, 796, 0x38},
    {send_carry_units, 797, 0x11},
    {send_carry_motion, 54, 0xce},
    {send_carry_bucket, 6, 0x00},
    {send_carry_bucket, 7, 0x00},
    {send_carry_bucket, 9, 0x00},
    {send_carry_units, 480, 0x70},
    {send_carry_units, 481, 0x12},
    {send_carry_units, 483, 0x38},
    {send_carry_units, 488, 0xe0},
    {send_carry_units, 489, 0x14},
    {send_carry_units, 491, 0x38},
    {send_carry_units, 586, 0xff},
    {send_carry_units, 617, 0x80},
    {send_carry_units, 796, 0x38},
    {send_carry_units, 797, 0x11},
    {send_carry_motion, 54, 0xce},
    {send_carry_bucket, 6, 0x00},
    {send_carry_bucket, 7, 0x00},
    {send_carry_bucket, 9, 0x00},
    {send_carry_units, 480, 0x00},
    {send_carry_units, 481, 0x00},
    {send_carry_units, 483, 0x00},
    {send_carry_units, 586, 0xff},
    {send_carry_units, 617, 0x00},
    {send_carry_units, 1108, 0xe0},
    {send_carry_units, 1109, 0x14},
    {send_carry_motion, 8, 0x00},
    {send_carry_motion, 12, 0x00},
    {send_carry_motion, 16, 0x00},
    {send_carry_motion, 32, 0x00},
    {send_carry_motion, 54, 0xcd},
    {send_carry_bucket, 6, 0x38},
    {send_carry_bucket, 7, 0x11},
    {send_carry_units, 480, 0x70},
    {send_carry_units, 481, 0x12},
    {send_carry_units, 483, 0x38},
    {send_carry_units, 488, 0xe0},
    {send_carry_units, 489, 0x14},
    {send_carry_units, 491, 0x38},
    {send_carry_units, 586, 0xff},
    {send_carry_units, 617, 0x80},
    {send_carry_units, 796, 0x38},
    {send_carry_units, 797, 0x11},
    {send_carry_motion, 54, 0xce},
    {send_carry_bucket, 6, 0x00},
    {send_carry_bucket, 7, 0x00},
    {send_carry_bucket, 9, 0x00},
    {send_carry_units, 480, 0x70},
    {send_carry_units, 481, 0x12},
    {send_carry_units, 483, 0x38},
    {send_carry_units, 488, 0xe0},
    {send_carry_units, 489, 0x14},
    {send_carry_units, 491, 0x38},
    {send_carry_units, 586, 0xff},
    {send_carry_units, 617, 0x80},
    {send_carry_units, 796, 0x38},
    {send_carry_units, 797, 0x11},
    {send_carry_motion, 54, 0xce},
    {send_carry_bucket, 6, 0x00},
    {send_carry_bucket, 7, 0x00},
    {send_carry_bucket, 9, 0x00},
    {send_carry_units, 616, 0x00},
    {send_carry_units, 619, 0x00},
};
enum SendCarryCalled : uint8_t { send_carry_calls_route, send_carry_calls_broadcast, send_carry_calls_sound, send_carry_calls_effect, send_carry_calls_orders, send_carry_calls_refresh };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SendCarryCall {
    SendCarryCalled called{};
    uint8_t argument_count{};
    SendCarryRef arguments[3]{};
    SendCarryRef result{};
};
inline constexpr SendCarryCall send_carry_calls[] = {
    {send_carry_calls_route, 0, {}, {-1, 33}},
    {send_carry_calls_broadcast, 3, {{-1, 33}, {-2, 0}, {-1, 7}}, {-1, 0}},
    {send_carry_calls_sound, 3, {{-3, 0}, {-1, 4}, {send_carry_units, 416}}, {-1, 0}},
    {send_carry_calls_effect, 2, {{send_carry_units, 416}, {-1, 123}}, {-1, 0}},
    {send_carry_calls_effect, 2, {{send_carry_units, 728}, {-1, 456}}, {-1, 0}},
    {send_carry_calls_refresh, 1, {{send_carry_units, 312}}, {-1, 0}},
    {send_carry_calls_route, 0, {}, {-1, 33}},
    {send_carry_calls_broadcast, 3, {{-1, 33}, {-2, 0}, {-1, 7}}, {-1, 0}},
    {send_carry_calls_sound, 3, {{-3, 0}, {-1, 4}, {send_carry_units, 416}}, {-1, 0}},
    {send_carry_calls_effect, 2, {{send_carry_units, 416}, {-1, 123}}, {-1, 0}},
    {send_carry_calls_refresh, 1, {{send_carry_units, 312}}, {-1, 0}},
    {send_carry_calls_route, 0, {}, {-1, 33}},
    {send_carry_calls_broadcast, 3, {{-1, 33}, {-2, 0}, {-1, 7}}, {-1, 0}},
    {send_carry_calls_orders, 1, {{send_carry_units, 312}}, {-1, 0}},
    {send_carry_calls_refresh, 1, {{send_carry_units, 312}}, {-1, 0}},
    {send_carry_calls_route, 0, {}, {-1, 33}},
    {send_carry_calls_broadcast, 3, {{-1, 33}, {-2, 0}, {-1, 7}}, {-1, 0}},
    {send_carry_calls_refresh, 1, {{send_carry_units, 312}}, {-1, 0}},
    {send_carry_calls_route, 0, {}, {-1, 33}},
    {send_carry_calls_broadcast, 3, {{-1, 33}, {-2, 0}, {-1, 7}}, {-1, 0}},
    {send_carry_calls_sound, 3, {{-3, 0}, {-1, 4}, {send_carry_units, 416}}, {-1, 0}},
    {send_carry_calls_effect, 2, {{send_carry_units, 416}, {-1, 123}}, {-1, 0}},
    {send_carry_calls_effect, 2, {{send_carry_units, 728}, {-1, 456}}, {-1, 0}},
    {send_carry_calls_refresh, 1, {{send_carry_units, 312}}, {-1, 0}},
    {send_carry_calls_route, 0, {}, {-1, 33}},
    {send_carry_calls_broadcast, 3, {{-1, 33}, {-2, 0}, {-1, 7}}, {-1, 0}},
    {send_carry_calls_refresh, 1, {{send_carry_units, 312}}, {-1, 0}},
    {send_carry_calls_route, 0, {}, {-1, 33}},
    {send_carry_calls_broadcast, 3, {{-1, 33}, {-2, 0}, {-1, 7}}, {-1, 0}},
    {send_carry_calls_refresh, 1, {{send_carry_units, 312}}, {-1, 0}},
    {send_carry_calls_route, 0, {}, {-1, 33}},
    {send_carry_calls_broadcast, 3, {{-1, 33}, {-2, 0}, {-1, 7}}, {-1, 0}},
    {send_carry_calls_refresh, 1, {{send_carry_units, 312}}, {-1, 0}},
    {send_carry_calls_route, 0, {}, {-1, 33}},
    {send_carry_calls_broadcast, 3, {{-1, 33}, {-2, 0}, {-1, 7}}, {-1, 0}},
    {send_carry_calls_refresh, 1, {{send_carry_units, 312}}, {-1, 0}},
    {send_carry_calls_route, 0, {}, {-1, 33}},
    {send_carry_calls_broadcast, 3, {{-1, 33}, {-2, 0}, {-1, 7}}, {-1, 0}},
    {send_carry_calls_route, 0, {}, {-1, 33}},
    {send_carry_calls_broadcast, 3, {{-1, 33}, {-2, 0}, {-1, 7}}, {-1, 0}},
    {send_carry_calls_sound, 3, {{-3, 0}, {-1, 4}, {send_carry_units, 416}}, {-1, 0}},
    {send_carry_calls_effect, 2, {{send_carry_units, 416}, {-1, 123}}, {-1, 0}},
    {send_carry_calls_effect, 2, {{send_carry_units, 728}, {-1, 456}}, {-1, 0}},
    {send_carry_calls_refresh, 1, {{send_carry_units, 312}}, {-1, 0}},
    {send_carry_calls_route, 0, {}, {-1, 33}},
    {send_carry_calls_broadcast, 3, {{-1, 33}, {-2, 0}, {-1, 7}}, {-1, 0}},
    {send_carry_calls_orders, 1, {{send_carry_units, 312}}, {-1, 0}},
    {send_carry_calls_refresh, 1, {{send_carry_units, 312}}, {-1, 0}},
    {send_carry_calls_route, 0, {}, {-1, 33}},
    {send_carry_calls_broadcast, 3, {{-1, 33}, {-2, 0}, {-1, 7}}, {-1, 0}},
};
// End of reference cases yywpksjhzt.
// Reference cases, generated: set ynmzxzsgkm, 2 cases. Do not edit by hand.
enum FlightCarryBuffer : int8_t { flight_carry_units, flight_carry_game, flight_carry_motion, flight_carry_seat, flight_carry_kind, flight_carry_bucket };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct FlightCarryRef {
    int8_t buffer{};
    int64_t offset{};
};
struct FlightCarryCase {
    FlightCarryRef child{};
    int32_t second{};
    int32_t third{};
    int32_t suppress{};
    FlightCarryRef units_motion{};
    FlightCarryRef units_bucket{};
    FlightCarryRef units_old{};
    FlightCarryRef units_head{};
    FlightCarryRef units_next{};
    FlightCarryRef units_seat{};
    int8_t units_piece{};
    uint32_t units_flags{};
    FlightCarryRef units_carrier{};
    FlightCarryRef units_target_head{};
    FlightCarryRef units_definition{};
    uint32_t units_target_flags{};
    FlightCarryRef units_old_head{};
    uint32_t units_old_flags{};
    FlightCarryRef units_sibling_next{};
    uint16_t units_slot{};
    uint16_t units_target_slot{};
    int32_t units_position[3]{};
    int32_t units_other_position[3]{};
    uint32_t units_motion_ref{};
    uint32_t units_seat_ref{};
    uint32_t units_kind_ref{};
    FlightCarryRef game_pool{};
    uint32_t game_base{};
    FlightCarryRef game_end{};
    uint32_t game_first{};
    uint32_t game_second{};
    uint32_t motion_speed{};
    uint32_t motion_velocity[3]{};
    uint16_t motion_flags{};
    uint32_t seat_active{};
    uint8_t seat_role{};
    uint32_t kind_flags{};
    FlightCarryRef bucket_head{};
    FlightCarryRef world{};
    /// Index into flight_carry_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into flight_carry_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr FlightCarryCase flight_carry_cases[] = {
    {{flight_carry_units, 312}, 11, 22, 1, {flight_carry_motion, 0}, {flight_carry_bucket, 0}, {flight_carry_units, 936}, {-1, 0}, {flight_carry_units, 1248}, {flight_carry_seat, 0}, 11, 16809989u, {-1, 0}, {-1, 0}, {flight_carry_kind, 0}, 16777216u, {flight_carry_units, 312}, 16777216u, {-1, 0}, 1u, 2u, {11, -33, 99}, {55, -88, 777}, 939625472u, 939625728u, 939625984u, {flight_carry_units, 0}, 939528192u, {flight_carry_units, 1248}, 123u, 456u, 7u, {1u, 2u, 3u}, 133u, 1u, 3u, 0u, {flight_carry_units, 1248}, {flight_carry_game, 0}, 0, 14, 0, 7},
    {{flight_carry_units, 312}, 11, 22, 1, {flight_carry_motion, 0}, {flight_carry_bucket, 0}, {flight_carry_units, 936}, {-1, 0}, {flight_carry_units, 1248}, {flight_carry_seat, 0}, 11, 16809989u, {-1, 0}, {-1, 0}, {flight_carry_kind, 0}, 16777216u, {flight_carry_units, 312}, 16777216u, {-1, 0}, 1u, 2u, {11, -33, 99}, {55, -88, 777}, 939625472u, 939625728u, 939625984u, {flight_carry_units, 0}, 939528192u, {flight_carry_units, 1248}, 123u, 456u, 7u, {1u, 2u, 3u}, 133u, 1u, 2u, 0u, {flight_carry_units, 1248}, {flight_carry_game, 0}, 14, 14, 7, 5},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct FlightCarryChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr FlightCarryChange flight_carry_changes[] = {
    {flight_carry_units, 480, 0x00},
    {flight_carry_units, 481, 0x00},
    {flight_carry_units, 483, 0x00},
    {flight_carry_units, 586, 0xff},
    {flight_carry_units, 617, 0x00},
    {flight_carry_units, 1108, 0xe0},
    {flight_carry_units, 1109, 0x14},
    {flight_carry_motion, 8, 0x00},
    {flight_carry_motion, 12, 0x00},
    {flight_carry_motion, 16, 0x00},
    {flight_carry_motion, 32, 0x00},
    {flight_carry_motion, 54, 0x86},
    {flight_carry_bucket, 6, 0x38},
    {flight_carry_bucket, 7, 0x11},
    {flight_carry_units, 480, 0x00},
    {flight_carry_units, 481, 0x00},
    {flight_carry_units, 483, 0x00},
    {flight_carry_units, 586, 0xff},
    {flight_carry_units, 617, 0x00},
    {flight_carry_units, 1108, 0xe0},
    {flight_carry_units, 1109, 0x14},
    {flight_carry_motion, 8, 0x00},
    {flight_carry_motion, 12, 0x00},
    {flight_carry_motion, 16, 0x00},
    {flight_carry_motion, 32, 0x00},
    {flight_carry_motion, 54, 0x86},
    {flight_carry_bucket, 6, 0x38},
    {flight_carry_bucket, 7, 0x11},
};
enum FlightCarryCalled : uint8_t { flight_carry_calls_route, flight_carry_calls_broadcast, flight_carry_calls_sound, flight_carry_calls_effect, flight_carry_calls_orders, flight_carry_calls_refresh, flight_carry_calls_clear_weapon_busy, flight_carry_calls_toggle_activity };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct FlightCarryCall {
    FlightCarryCalled called{};
    uint8_t argument_count{};
    FlightCarryRef arguments[3]{};
    FlightCarryRef result{};
};
inline constexpr FlightCarryCall flight_carry_calls[] = {
    {flight_carry_calls_clear_weapon_busy, 2, {{flight_carry_units, 312}, {-1, 3}}, {-1, 0}},
    {flight_carry_calls_route, 0, {}, {-1, 33}},
    {flight_carry_calls_broadcast, 3, {{-1, 33}, {-2, 0}, {-1, 7}}, {-1, 0}},
    {flight_carry_calls_sound, 3, {{-3, 0}, {-1, 4}, {flight_carry_units, 416}}, {-1, 0}},
    {flight_carry_calls_effect, 2, {{flight_carry_units, 416}, {-1, 123}}, {-1, 0}},
    {flight_carry_calls_refresh, 1, {{flight_carry_units, 312}}, {-1, 0}},
    {flight_carry_calls_toggle_activity, 3, {{flight_carry_units, 312}, {-1, 1}, {-1, 1}}, {-1, 0}},
    {flight_carry_calls_clear_weapon_busy, 2, {{flight_carry_units, 312}, {-1, 3}}, {-1, 0}},
    {flight_carry_calls_route, 0, {}, {-1, 33}},
    {flight_carry_calls_broadcast, 3, {{-1, 33}, {-2, 0}, {-1, 7}}, {-1, 0}},
    {flight_carry_calls_refresh, 1, {{flight_carry_units, 312}}, {-1, 0}},
    {flight_carry_calls_toggle_activity, 3, {{flight_carry_units, 312}, {-1, 1}, {-1, 1}}, {-1, 0}},
};
// End of reference cases ynmzxzsgkm.
// clang-format on

using Bytes = std::array<uint8_t, 7>;

// Broadcast buffers in case order. Empty rows made no broadcast.
constexpr Bytes send_bytes[] = {
    {7, 1, 0, 2, 0, 255, 254},
    {7, 1, 0, 0, 0, 255, 253},
    {7, 1, 0, 2, 0, 5, 254},
    {7, 1, 0, 2, 0, 255, 254},
    {7, 1, 0, 2, 0, 255, 254},
    {7, 1, 0, 0, 0, 255, 253},
    {7, 1, 0, 2, 0, 255, 254},
    {7, 1, 0, 2, 0, 255, 254},
    {7, 1, 0, 0, 0, 255, 253},
    {},
    {7, 65, 1, 0, 2, 19, 253},
    {},
    {},
    {},
    {7, 1, 0, 2, 0, 255, 254},
    {},
    {},
    {7, 1, 0, 2, 0, 255, 254},
    {7, 1, 0, 2, 0, 255, 254},
};
constexpr Bytes flight_bytes[] = {
    {7, 1, 0, 0, 0, 255, 2},
    {7, 1, 0, 0, 0, 255, 2},
};

enum class Event { route, broadcast, sound, effect, orders, refresh, clear, activity };

struct Call {
    Event event{};
    std::array<ReceiveCarryRef, 3> args{};
    std::size_t count{};
    uint32_t result{};
};

struct Records {
    std::array<KingdomsUnit, 5> units{};
    movement::Motion motion{};
    map::GridCell cell{};
    KingdomsPlayer seat{};
    KingdomsUnitDef definition{};
    KingdomsGame game{};
};

/// The grid indexes its list by slot. The carrier and its siblings hold
/// unit references. Compare both lists in the same reference space.
oa_ref32 ref(oa_ref32 base, auto value) {
    return value.buffer < 0 ? 0 : base + static_cast<uint32_t>(value.offset);
}

void populate(Records& r, const auto& c) {
    r.game.unit_array_begin = c.game_base;
    r.game.unit_array_end = ref(c.game_base, c.game_end);
    r.game.fx_mindspin = c.game_first;
    r.game.fx_transswirl = c.game_second;
    auto& child = r.units[1];
    child.motion = c.units_motion_ref;
    child.slot_index = c.units_slot;
    child.pos_x = c.units_position[0];
    child.pos_y = c.units_position[1];
    child.pos_z = c.units_position[2];
    child.carrier = ref(c.game_base, c.units_old);
    child.chain = ref(c.game_base, c.units_head);
    child.chain_next = ref(c.game_base, c.units_next);
    child.seat = c.units_seat_ref;
    child.attach_piece = c.units_piece;
    child.flags = c.units_flags;
    auto& parent = r.units[2];
    parent.slot_index = c.units_target_slot;
    parent.pos_x = c.units_other_position[0];
    parent.pos_y = c.units_other_position[1];
    parent.pos_z = c.units_other_position[2];
    parent.carrier = ref(c.game_base, c.units_carrier);
    parent.chain = ref(c.game_base, c.units_target_head);
    parent.def = c.units_kind_ref;
    parent.flags = c.units_target_flags;
    r.units[3].chain = ref(c.game_base, c.units_old_head);
    r.units[3].flags = c.units_old_flags;
    r.units[4].chain_next = ref(c.game_base, c.units_sibling_next);
    r.cell.head = ref(c.game_base, c.bucket_head);
    r.motion.speed = static_cast<int32_t>(c.motion_speed);
    r.motion.along = static_cast<int32_t>(c.motion_velocity[0]);
    r.motion.cross = static_cast<int32_t>(c.motion_velocity[1]);
    r.motion.lateral = static_cast<int32_t>(c.motion_velocity[2]);
    r.motion.flags = c.motion_flags;
    r.seat.occupied = c.seat_active;
    r.seat.status = c.seat_role;
    r.definition.trait_flags = c.kind_flags;
}

struct Run {
    std::unique_ptr<Records> data = std::make_unique<Records>();
    std::unique_ptr<Records> expected = std::make_unique<Records>();
    std::array<Call, 8> calls{};
    std::size_t count{};
    Bytes bytes{};
    bool clear_during_send{};

    explicit Run(const auto& c) {
        populate(*data, c);
        *expected = *data;
        data->cell.head = static_cast<uint32_t>(c.bucket_head.offset / 312);
    }

    static Run& get(void* context) { return *static_cast<Run*>(context); }

    void note(Event event, std::initializer_list<ReceiveCarryRef> args, uint32_t result = 0) {
        OA_CHECK(count < calls.size());
        if (count >= calls.size())
            return;
        auto& call = calls[count++];
        call.event = event;
        call.result = result;
        for (auto arg : args)
            call.args[call.count++] = arg;
    }

    ReceiveCarryRef child(const KingdomsUnit& u) {
        OA_CHECK(&u == &data->units[1]);
        return {receive_carry_units, 312};
    }

    ReceiveCarryRef point(const map::CellPoint& p) {
        if (p.x == 11 && p.y == -33 && p.z == 99)
            return {receive_carry_units, 416};
        OA_CHECK(p.x == 55 && p.y == -88 && p.z == 777);
        return {receive_carry_units, 728};
    }

    movement::CarryLinks owners() {
        movement::CarryLinks hooks{};
        hooks.context = this;
        hooks.game = &data->game;
        hooks.units = data->units;
        hooks.motion = [](void* ctx, oa_ref32 id) {
            auto& run = get(ctx);
            OA_CHECK(id == run.expected->units[1].motion);
            return &run.data->motion;
        };
        hooks.seat = [](void* ctx, oa_ref32 id) -> const KingdomsPlayer* {
            auto& run = get(ctx);
            OA_CHECK(id == run.expected->units[1].seat);
            return &run.data->seat;
        };
        hooks.definition = [](void* ctx, oa_ref32 id) -> const KingdomsUnitDef* {
            auto& run = get(ctx);
            OA_CHECK(id == run.expected->units[2].def);
            return &run.data->definition;
        };
        hooks.grid_cell = [](void* ctx, const KingdomsUnit& u) {
            auto& run = get(ctx);
            OA_CHECK(&u == &run.data->units[1]);
            return &run.data->cell;
        };
        hooks.local_route = [](void* ctx) {
            get(ctx).note(Event::route, {}, 33);
            return 33u;
        };
        hooks.broadcast_record = [](void* ctx, uint32_t from, const KingdomsCarryRecord& record) {
            auto& run = get(ctx);
            run.note(Event::broadcast, {{-1, from}, {-2, 0}, {-1, sizeof record}});
            std::memcpy(run.bytes.data(), &record, sizeof record);
            OA_CHECK(
                std::memcmp(&run.data->units, &run.expected->units, sizeof run.data->units) == 0
            );
            if (run.clear_during_send)
                run.data->units[1].flags = 0;
            return 0u;
        };
        hooks.play_sound =
            [](void* ctx, const char* name, int32_t priority, const map::CellPoint& p) {
                auto& run = get(ctx);
                const auto& u = run.data->units[1];
                OA_CHECK(std::strcmp(name, u.carrier ? "load" : "unload") == 0);
                run.note(Event::sound, {{-3, 0}, {-1, priority}, run.point(p)});
            };
        hooks.spawn_effect = [](void* ctx, const map::CellPoint& p, oa_ref32 id) {
            auto& run = get(ctx);
            run.note(Event::effect, {run.point(p), {-1, id}});
        };
        hooks.queue_becarried = [](void* ctx, KingdomsUnit& u) {
            auto& run = get(ctx);
            OA_CHECK(u.carrier == run.data->game.unit_array_begin + 624);
            run.note(Event::orders, {run.child(u)});
        };
        hooks.refresh = [](void* ctx, KingdomsUnit& u) {
            auto& run = get(ctx);
            run.note(Event::refresh, {run.child(u)});
        };
        return hooks;
    }

    void check_calls(const auto& c, const auto& rows, const auto& events) const {
        OA_CHECK(count == c.call_count);
        for (std::size_t i = 0; i < count && i < c.call_count; ++i) {
            const auto& actual = calls[i];
            const auto& want = rows[c.first_call + i];
            OA_CHECK(actual.event == events[want.called]);
            OA_CHECK(actual.count == want.argument_count);
            OA_CHECK(want.result.buffer == -1 && actual.result == want.result.offset);
            for (std::size_t j = 0; j < actual.count; ++j) {
                OA_CHECK(actual.args[j].buffer == want.arguments[j].buffer);
                OA_CHECK(actual.args[j].offset == want.arguments[j].offset);
            }
        }
    }

    void check_records(const auto& c, const auto& changes) {
        const auto expand = [&](uint32_t index) { return index ? c.game_base + 312 * index : 0u; };
        data->cell.head = expand(data->cell.head);
        auto& u = data->units[1];
        if (!u.carrier)
            u.chain_next = expand(u.chain_next);
        for (uint32_t i = 0; i < c.change_count; ++i) {
            const auto& row = changes[c.first_change + i];
            const auto update = [&](auto& record) {
                OA_CHECK(row.offset < sizeof record);
                if (row.offset < sizeof record)
                    reinterpret_cast<unsigned char*>(&record)[row.offset] = row.value;
            };
            if (row.buffer == c.game_pool.buffer)
                update(expected->units);
            else if (row.buffer == c.units_motion.buffer)
                update(expected->motion);
            else if (row.buffer == c.units_bucket.buffer)
                update(expected->cell);
            else
                OA_CHECK(false);
        }
        OA_CHECK(std::memcmp(&data->units, &expected->units, sizeof data->units) == 0);
        OA_CHECK(std::memcmp(&data->motion, &expected->motion, sizeof data->motion) == 0);
        OA_CHECK(std::memcmp(&data->cell, &expected->cell, sizeof data->cell) == 0);
        OA_CHECK(std::memcmp(&data->game, &expected->game, sizeof data->game) == 0);
        OA_CHECK(std::memcmp(&data->seat, &expected->seat, sizeof data->seat) == 0);
        OA_CHECK(
            std::memcmp(&data->definition, &expected->definition, sizeof data->definition) == 0
        );
    }
};

void receive_links() {
    constexpr Event events[]{Event::sound, Event::effect, Event::orders, Event::refresh};
    for (const auto& c : receive_carry_cases) {
        Run run(c);
        const KingdomsCarryRecord record{
            c.link_type,
            {static_cast<uint8_t>(c.link_child), static_cast<uint8_t>(c.link_child >> 8)},
            {static_cast<uint8_t>(c.link_parent), static_cast<uint8_t>(c.link_parent >> 8)},
            c.link_piece,
            c.link_mode
        };
        movement::net_handle_carry_link(run.owners(), record, c.play);
        run.check_calls(c, receive_carry_calls, events);
        run.check_records(c, receive_carry_changes);
    }
}

void send_links() {
    constexpr Event events[]{
        Event::route, Event::broadcast, Event::sound, Event::effect, Event::orders, Event::refresh
    };
    static_assert(std::size(send_bytes) == std::size(send_carry_cases));
    std::size_t index = 0;
    for (const auto& c : send_carry_cases) {
        Run run(c);
        // This broadcast takes the child out of play before local handling.
        run.clear_during_send = index == 18;
        auto& pool = run.data->units;
        movement::net_send_carry_link(
            run.owners(),
            pool[static_cast<std::size_t>(c.child.offset / 312)],
            c.parent.buffer < 0 ? nullptr : &pool[static_cast<std::size_t>(c.parent.offset / 312)],
            c.piece,
            c.mode,
            static_cast<int32_t>(c.play)
        );
        OA_CHECK(run.bytes == send_bytes[index]);
        run.check_calls(c, send_carry_calls, events);
        run.check_records(c, send_carry_changes);
        ++index;
    }
}

void begin_flights() {
    constexpr Event events[]{
        Event::route,
        Event::broadcast,
        Event::sound,
        Event::effect,
        Event::orders,
        Event::refresh,
        Event::clear,
        Event::activity
    };
    static_assert(std::size(flight_bytes) == std::size(flight_carry_cases));
    std::size_t index = 0;
    for (const auto& c : flight_carry_cases) {
        Run run(c);
        movement::GroundHooks ground{};
        ground.context = &run;
        ground.carry = run.owners();
        ground.clear_weapon_busy = [](void* ctx, KingdomsUnit* u, int32_t slots) {
            auto& log = Run::get(ctx);
            log.note(Event::clear, {log.child(*u), {-1, slots}});
        };
        ground.toggle_activity = [](void* ctx, KingdomsUnit* u, int32_t kind, int32_t value) {
            auto& log = Run::get(ctx);
            OA_CHECK(!u->carrier && log.data->motion.flags == 134);
            log.note(Event::activity, {log.child(*u), {-1, kind}, {-1, value}});
        };
        auto& r = *run.data;
        movement::sim_begin_flight(
            r.units[1], c.second, c.third, c.suppress, &r.motion, r.game, {}, {}, ground
        );
        OA_CHECK(run.bytes == flight_bytes[index]);
        run.check_calls(c, flight_carry_calls, events);
        run.check_records(c, flight_carry_changes);
        ++index;
    }
}

} // namespace

int main() {
    receive_links();
    send_links();
    begin_flights();
    return oa::test::check_exit_status();
}
