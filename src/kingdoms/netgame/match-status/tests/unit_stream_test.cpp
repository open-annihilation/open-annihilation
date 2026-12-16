// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/netgame/match_status/unit_stream.hpp"
#include "oa/test/check.hpp"

#include <array>
#include <cstring>
#include <memory>

namespace {
using namespace oa::kingdoms;
using namespace oa::kingdoms::netgame::match_status;
namespace net = oa::netgame;

// clang-format off
// Reference cases, generated: set mjgghmkzgp, 18 cases. Do not edit by hand.
enum UnitReceiverBuffer : int8_t { unit_receiver_game, unit_receiver_defs, unit_receiver_root, unit_receiver_settings, unit_receiver_sender, unit_receiver_units, unit_receiver_motion, unit_receiver_driver, unit_receiver_methods, unit_receiver_stream };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct UnitReceiverRef {
    int8_t buffer{};
    int64_t offset{};
};
struct UnitReceiverCase {
    const char* name{};
    UnitReceiverRef player{};
    UnitReceiverRef packet{};
    uint32_t game_count{};
    uint32_t game_bits{};
    UnitReceiverRef game_defs{};
    uint32_t defs_trait{};
    UnitReceiverRef root_settings{};
    int32_t settings_modulus{};
    uint32_t sender_used{};
    uint32_t sender_tick{};
    UnitReceiverRef sender_start{};
    UnitReceiverRef sender_last{};
    uint8_t sender_role{};
    uint16_t units_type0{};
    UnitReceiverRef units_motion0{};
    UnitReceiverRef units_seat0{};
    uint32_t units_flags0{};
    uint16_t units_type1{};
    UnitReceiverRef units_motion1{};
    UnitReceiverRef units_seat1{};
    uint32_t units_flags1{};
    uint16_t units_type2{};
    UnitReceiverRef units_motion2{};
    UnitReceiverRef units_seat2{};
    uint32_t units_flags2{};
    UnitReceiverRef motion_driver{};
    UnitReceiverRef driver_methods{};
    UnitReceiverRef methods_apply{};
    uint32_t stream_part0{};
    uint32_t stream_part1{};
    uint32_t stream_part2{};
    uint32_t stream_part3{};
    uint32_t stream_part4{};
    uint32_t stream_part5{};
    UnitReceiverRef match{};
    UnitReceiverRef holder{};
    /// Index into unit_receiver_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into unit_receiver_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr UnitReceiverCase unit_receiver_cases[] = {
    {"empty list", {unit_receiver_sender, 0}, {unit_receiver_stream, 0}, 4u, 3u, {unit_receiver_defs, 0}, 2048u, {unit_receiver_settings, 0}, 3, 1u, 41u, {unit_receiver_units, 0}, {unit_receiver_units, 624}, 3u, 1u, {unit_receiver_motion, 0}, {unit_receiver_sender, 0}, 16777216u, 1u, {-1, 0}, {unit_receiver_sender, 0}, 16777216u, 1u, {unit_receiver_motion, 0}, {unit_receiver_sender, 0}, 16781312u, {unit_receiver_driver, 0}, {unit_receiver_methods, 0}, {-1, 131104}, 16779820u, 4278190080u, 255u, 0u, 0u, 0u, {unit_receiver_game, 0}, {unit_receiver_root, 0}, 0, 1, 0, 5},
    {"rotate", {unit_receiver_sender, 0}, {unit_receiver_stream, 0}, 4u, 3u, {unit_receiver_defs, 0}, 2048u, {unit_receiver_settings, 0}, 3, 1u, 41u, {unit_receiver_units, 0}, {unit_receiver_units, 624}, 3u, 1u, {unit_receiver_motion, 0}, {unit_receiver_sender, 0}, 16777216u, 1u, {-1, 0}, {unit_receiver_sender, 0}, 16777216u, 1u, {unit_receiver_motion, 0}, {unit_receiver_sender, 0}, 16781312u, {unit_receiver_driver, 0}, {unit_receiver_methods, 0}, {-1, 131104}, 83888684u, 4278190080u, 255u, 0u, 0u, 0u, {unit_receiver_game, 0}, {unit_receiver_root, 0}, 1, 1, 5, 5},
    {"short period", {unit_receiver_sender, 0}, {unit_receiver_stream, 0}, 4u, 3u, {unit_receiver_defs, 0}, 2048u, {unit_receiver_settings, 0}, 2, 1u, 41u, {unit_receiver_units, 0}, {unit_receiver_units, 624}, 3u, 1u, {unit_receiver_motion, 0}, {unit_receiver_sender, 0}, 16777216u, 1u, {-1, 0}, {unit_receiver_sender, 0}, 16777216u, 1u, {unit_receiver_motion, 0}, {unit_receiver_sender, 0}, 16781312u, {unit_receiver_driver, 0}, {unit_receiver_methods, 0}, {-1, 131104}, 67111468u, 4278190080u, 255u, 0u, 0u, 0u, {unit_receiver_game, 0}, {unit_receiver_root, 0}, 2, 1, 10, 5},
    {"no window", {unit_receiver_sender, 0}, {unit_receiver_stream, 0}, 4u, 3u, {unit_receiver_defs, 0}, 2048u, {unit_receiver_settings, 0}, 3, 1u, 41u, {-1, 0}, {unit_receiver_units, 624}, 3u, 1u, {unit_receiver_motion, 0}, {unit_receiver_sender, 0}, 16777216u, 1u, {-1, 0}, {unit_receiver_sender, 0}, 16777216u, 1u, {unit_receiver_motion, 0}, {unit_receiver_sender, 0}, 16781312u, {unit_receiver_driver, 0}, {unit_receiver_methods, 0}, {-1, 131104}, 100665900u, 4278190080u, 255u, 0u, 0u, 0u, {unit_receiver_game, 0}, {unit_receiver_root, 0}, 3, 0, 15, 0},
    {"no end", {unit_receiver_sender, 0}, {unit_receiver_stream, 0}, 4u, 3u, {unit_receiver_defs, 0}, 2048u, {unit_receiver_settings, 0}, 3, 1u, 41u, {unit_receiver_units, 0}, {-1, 0}, 3u, 1u, {unit_receiver_motion, 0}, {unit_receiver_sender, 0}, 16777216u, 1u, {-1, 0}, {unit_receiver_sender, 0}, 16777216u, 1u, {unit_receiver_motion, 0}, {unit_receiver_sender, 0}, 16781312u, {unit_receiver_driver, 0}, {unit_receiver_methods, 0}, {-1, 131104}, 117443116u, 4278190080u, 255u, 0u, 0u, 0u, {unit_receiver_game, 0}, {unit_receiver_root, 0}, 3, 0, 15, 0},
    {"negative slot", {unit_receiver_sender, 0}, {unit_receiver_stream, 0}, 4u, 3u, {unit_receiver_defs, 0}, 2048u, {unit_receiver_settings, 0}, 3, 1u, 41u, {unit_receiver_units, 0}, {unit_receiver_units, 624}, 3u, 1u, {unit_receiver_motion, 0}, {unit_receiver_sender, 0}, 16777216u, 1u, {-1, 0}, {unit_receiver_sender, 0}, 16777216u, 1u, {unit_receiver_motion, 0}, {unit_receiver_sender, 0}, 16781312u, {unit_receiver_driver, 0}, {unit_receiver_methods, 0}, {-1, 131104}, 134220844u, 4261412864u, 134216191u, 0u, 0u, 0u, {unit_receiver_game, 0}, {unit_receiver_root, 0}, 3, 1, 15, 4},
    {"after window", {unit_receiver_sender, 0}, {unit_receiver_stream, 0}, 4u, 3u, {unit_receiver_defs, 0}, 2048u, {unit_receiver_settings, 0}, 3, 1u, 41u, {unit_receiver_units, 0}, {unit_receiver_units, 624}, 3u, 1u, {unit_receiver_motion, 0}, {unit_receiver_sender, 0}, 16777216u, 1u, {-1, 0}, {unit_receiver_sender, 0}, 16777216u, 1u, {unit_receiver_motion, 0}, {unit_receiver_sender, 0}, 16781312u, {unit_receiver_driver, 0}, {unit_receiver_methods, 0}, {-1, 131104}, 150998060u, 50331648u, 134215936u, 0u, 0u, 0u, {unit_receiver_game, 0}, {unit_receiver_root, 0}, 4, 1, 19, 4},
    {"after table", {unit_receiver_sender, 0}, {unit_receiver_stream, 0}, 4u, 3u, {unit_receiver_defs, 0}, 2048u, {unit_receiver_settings, 0}, 3, 1u, 41u, {unit_receiver_units, 0}, {unit_receiver_units, 624}, 3u, 1u, {unit_receiver_motion, 0}, {unit_receiver_sender, 0}, 16777216u, 1u, {-1, 0}, {unit_receiver_sender, 0}, 16777216u, 1u, {unit_receiver_motion, 0}, {unit_receiver_sender, 0}, 16781312u, {unit_receiver_driver, 0}, {unit_receiver_methods, 0}, {-1, 131104}, 167775276u, 0u, 134216704u, 0u, 0u, 0u, {unit_receiver_game, 0}, {unit_receiver_root, 0}, 5, 1, 23, 4},
    {"live", {unit_receiver_sender, 0}, {unit_receiver_stream, 0}, 4u, 3u, {unit_receiver_defs, 0}, 2048u, {unit_receiver_settings, 0}, 3, 1u, 41u, {unit_receiver_units, 0}, {unit_receiver_units, 624}, 3u, 1u, {unit_receiver_motion, 0}, {unit_receiver_sender, 0}, 16777216u, 1u, {-1, 0}, {unit_receiver_sender, 0}, 16777216u, 1u, {unit_receiver_motion, 0}, {unit_receiver_sender, 0}, 16781312u, {unit_receiver_driver, 0}, {unit_receiver_methods, 0}, {-1, 131104}, 184552492u, 0u, 134215936u, 0u, 0u, 0u, {unit_receiver_game, 0}, {unit_receiver_root, 0}, 6, 1, 27, 6},
    {"last", {unit_receiver_sender, 0}, {unit_receiver_stream, 0}, 4u, 3u, {unit_receiver_defs, 0}, 2048u, {unit_receiver_settings, 0}, 3, 1u, 41u, {unit_receiver_units, 0}, {unit_receiver_units, 624}, 3u, 1u, {unit_receiver_motion, 0}, {unit_receiver_sender, 0}, 16777216u, 1u, {-1, 0}, {unit_receiver_sender, 0}, 16777216u, 1u, {unit_receiver_motion, 0}, {unit_receiver_sender, 0}, 16781312u, {unit_receiver_driver, 0}, {unit_receiver_methods, 0}, {-1, 131104}, 201329708u, 33554432u, 134215936u, 0u, 0u, 0u, {unit_receiver_game, 0}, {unit_receiver_root, 0}, 7, 1, 33, 6},
    {"not moving", {unit_receiver_sender, 0}, {unit_receiver_stream, 0}, 4u, 3u, {unit_receiver_defs, 0}, 2048u, {unit_receiver_settings, 0}, 3, 1u, 41u, {unit_receiver_units, 0}, {unit_receiver_units, 624}, 3u, 1u, {unit_receiver_motion, 0}, {unit_receiver_sender, 0}, 16777216u, 1u, {-1, 0}, {unit_receiver_sender, 0}, 16777216u, 1u, {unit_receiver_motion, 0}, {unit_receiver_sender, 0}, 16781312u, {unit_receiver_driver, 0}, {unit_receiver_methods, 0}, {-1, 131104}, 218106924u, 16777216u, 134215936u, 0u, 0u, 0u, {unit_receiver_game, 0}, {unit_receiver_root, 0}, 8, 1, 39, 6},
    {"flyer", {unit_receiver_sender, 0}, {unit_receiver_stream, 0}, 4u, 3u, {unit_receiver_defs, 0}, 2048u, {unit_receiver_settings, 0}, 3, 1u, 41u, {unit_receiver_units, 0}, {unit_receiver_units, 624}, 3u, 1u, {unit_receiver_motion, 0}, {unit_receiver_sender, 0}, 16777216u, 1u, {-1, 0}, {unit_receiver_sender, 0}, 16777216u, 1u, {unit_receiver_motion, 0}, {unit_receiver_sender, 0}, 16781312u, {unit_receiver_driver, 0}, {unit_receiver_methods, 0}, {-1, 131104}, 234884140u, 0u, 134216192u, 0u, 0u, 0u, {unit_receiver_game, 0}, {unit_receiver_root, 0}, 9, 1, 45, 7},
    {"inactive", {unit_receiver_sender, 0}, {unit_receiver_stream, 0}, 4u, 3u, {unit_receiver_defs, 0}, 2048u, {unit_receiver_settings, 0}, 3, 0u, 41u, {unit_receiver_units, 0}, {unit_receiver_units, 624}, 3u, 1u, {unit_receiver_motion, 0}, {unit_receiver_sender, 0}, 16777216u, 1u, {-1, 0}, {unit_receiver_sender, 0}, 16777216u, 1u, {unit_receiver_motion, 0}, {unit_receiver_sender, 0}, 16781312u, {unit_receiver_driver, 0}, {unit_receiver_methods, 0}, {-1, 131104}, 251661356u, 0u, 134215936u, 0u, 0u, 0u, {unit_receiver_game, 0}, {unit_receiver_root, 0}, 10, 1, 52, 6},
    {"local", {unit_receiver_sender, 0}, {unit_receiver_stream, 0}, 4u, 3u, {unit_receiver_defs, 0}, 2048u, {unit_receiver_settings, 0}, 3, 1u, 41u, {unit_receiver_units, 0}, {unit_receiver_units, 624}, 1u, 1u, {unit_receiver_motion, 0}, {unit_receiver_sender, 0}, 16777216u, 1u, {-1, 0}, {unit_receiver_sender, 0}, 16777216u, 1u, {unit_receiver_motion, 0}, {unit_receiver_sender, 0}, 16781312u, {unit_receiver_driver, 0}, {unit_receiver_methods, 0}, {-1, 131104}, 268438572u, 0u, 134215936u, 0u, 0u, 0u, {unit_receiver_game, 0}, {unit_receiver_root, 0}, 11, 1, 58, 6},
    {"dead", {unit_receiver_sender, 0}, {unit_receiver_stream, 0}, 4u, 3u, {unit_receiver_defs, 0}, 2048u, {unit_receiver_settings, 0}, 3, 1u, 41u, {unit_receiver_units, 0}, {unit_receiver_units, 624}, 3u, 1u, {unit_receiver_motion, 0}, {unit_receiver_sender, 0}, 0u, 1u, {-1, 0}, {unit_receiver_sender, 0}, 16777216u, 1u, {unit_receiver_motion, 0}, {unit_receiver_sender, 0}, 16781312u, {unit_receiver_driver, 0}, {unit_receiver_methods, 0}, {-1, 131104}, 285215788u, 0u, 134215936u, 0u, 0u, 0u, {unit_receiver_game, 0}, {unit_receiver_root, 0}, 12, 1, 64, 4},
    {"multiple", {unit_receiver_sender, 0}, {unit_receiver_stream, 0}, 4u, 3u, {unit_receiver_defs, 0}, 2048u, {unit_receiver_settings, 0}, 3, 1u, 41u, {unit_receiver_units, 0}, {unit_receiver_units, 624}, 3u, 1u, {unit_receiver_motion, 0}, {unit_receiver_sender, 0}, 16777216u, 1u, {-1, 0}, {unit_receiver_sender, 0}, 16777216u, 1u, {unit_receiver_motion, 0}, {unit_receiver_sender, 0}, 16781312u, {unit_receiver_driver, 0}, {unit_receiver_methods, 0}, {-1, 131104}, 301994284u, 33554432u, 134220032u, 4294852608u, 1u, 0u, {unit_receiver_game, 0}, {unit_receiver_root, 0}, 13, 1, 68, 8},
    {"early stop", {unit_receiver_sender, 0}, {unit_receiver_stream, 0}, 4u, 3u, {unit_receiver_defs, 0}, 2048u, {unit_receiver_settings, 0}, 3, 1u, 41u, {unit_receiver_units, 0}, {unit_receiver_units, 624}, 3u, 1u, {unit_receiver_motion, 0}, {unit_receiver_sender, 0}, 16777216u, 1u, {-1, 0}, {unit_receiver_sender, 0}, 16777216u, 1u, {unit_receiver_motion, 0}, {unit_receiver_sender, 0}, 16781312u, {unit_receiver_driver, 0}, {unit_receiver_methods, 0}, {-1, 131104}, 318770988u, 0u, 3221231872u, 16383u, 0u, 0u, {unit_receiver_game, 0}, {unit_receiver_root, 0}, 14, 1, 76, 5},
    {"dying", {unit_receiver_sender, 0}, {unit_receiver_stream, 0}, 4u, 3u, {unit_receiver_defs, 0}, 2048u, {unit_receiver_settings, 0}, 3, 1u, 41u, {unit_receiver_units, 0}, {unit_receiver_units, 624}, 3u, 1u, {unit_receiver_motion, 0}, {unit_receiver_sender, 0}, 285212672u, 1u, {-1, 0}, {unit_receiver_sender, 0}, 16777216u, 1u, {unit_receiver_motion, 0}, {unit_receiver_sender, 0}, 16781312u, {unit_receiver_driver, 0}, {unit_receiver_methods, 0}, {-1, 131104}, 335547436u, 0u, 134216448u, 0u, 0u, 0u, {unit_receiver_game, 0}, {unit_receiver_root, 0}, 15, 1, 81, 6},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct UnitReceiverChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr UnitReceiverChange unit_receiver_changes[] = {
    {unit_receiver_sender, 24, 0x01},
    {unit_receiver_sender, 24, 0x05},
    {unit_receiver_sender, 24, 0x04},
    {unit_receiver_sender, 24, 0x08},
    {unit_receiver_sender, 24, 0x09},
    {unit_receiver_sender, 24, 0x0a},
    {unit_receiver_sender, 24, 0x0b},
    {unit_receiver_sender, 24, 0x0c},
    {unit_receiver_sender, 24, 0x0d},
    {unit_receiver_sender, 24, 0x0e},
    {unit_receiver_sender, 24, 0x0f},
    {unit_receiver_sender, 24, 0x10},
    {unit_receiver_sender, 24, 0x11},
    {unit_receiver_sender, 24, 0x12},
    {unit_receiver_sender, 24, 0x13},
    {unit_receiver_sender, 24, 0x14},
};
enum UnitReceiverCalled : uint8_t { unit_receiver_calls_move, unit_receiver_calls_settle, unit_receiver_calls_full, unit_receiver_calls_ground, unit_receiver_calls_fly, unit_receiver_calls_release, unit_receiver_calls_delta };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct UnitReceiverCall {
    UnitReceiverCalled called{};
    uint8_t argument_count{};
    UnitReceiverRef arguments[2]{};
    UnitReceiverRef result{};
};
inline constexpr UnitReceiverCall unit_receiver_calls[] = {
    {unit_receiver_calls_move, 2, {{unit_receiver_motion, 0}, {unit_receiver_units, 0}}, {-1, 0}},
    {unit_receiver_calls_settle, 1, {{unit_receiver_units, 0}}, {-1, 0}},
    {unit_receiver_calls_settle, 1, {{unit_receiver_units, 312}}, {-1, 0}},
    {unit_receiver_calls_settle, 1, {{unit_receiver_units, 624}}, {-1, 0}},
    {unit_receiver_calls_full, 2, {{-2, 0}, {unit_receiver_units, 312}}, {-1, 0}},
    {unit_receiver_calls_move, 2, {{unit_receiver_motion, 0}, {unit_receiver_units, 0}}, {-1, 0}},
    {unit_receiver_calls_settle, 1, {{unit_receiver_units, 0}}, {-1, 0}},
    {unit_receiver_calls_settle, 1, {{unit_receiver_units, 312}}, {-1, 0}},
    {unit_receiver_calls_settle, 1, {{unit_receiver_units, 624}}, {-1, 0}},
    {unit_receiver_calls_full, 2, {{-2, 0}, {unit_receiver_units, 624}}, {-1, 0}},
    {unit_receiver_calls_move, 2, {{unit_receiver_motion, 0}, {unit_receiver_units, 0}}, {-1, 0}},
    {unit_receiver_calls_settle, 1, {{unit_receiver_units, 0}}, {-1, 0}},
    {unit_receiver_calls_settle, 1, {{unit_receiver_units, 312}}, {-1, 0}},
    {unit_receiver_calls_settle, 1, {{unit_receiver_units, 624}}, {-1, 0}},
    {unit_receiver_calls_full, 2, {{-2, 0}, {unit_receiver_units, 0}}, {-1, 0}},
    {unit_receiver_calls_move, 2, {{unit_receiver_motion, 0}, {unit_receiver_units, 0}}, {-1, 0}},
    {unit_receiver_calls_settle, 1, {{unit_receiver_units, 0}}, {-1, 0}},
    {unit_receiver_calls_settle, 1, {{unit_receiver_units, 312}}, {-1, 0}},
    {unit_receiver_calls_settle, 1, {{unit_receiver_units, 624}}, {-1, 0}},
    {unit_receiver_calls_move, 2, {{unit_receiver_motion, 0}, {unit_receiver_units, 0}}, {-1, 0}},
    {unit_receiver_calls_settle, 1, {{unit_receiver_units, 0}}, {-1, 0}},
    {unit_receiver_calls_settle, 1, {{unit_receiver_units, 312}}, {-1, 0}},
    {unit_receiver_calls_settle, 1, {{unit_receiver_units, 624}}, {-1, 0}},
    {unit_receiver_calls_move, 2, {{unit_receiver_motion, 0}, {unit_receiver_units, 0}}, {-1, 0}},
    {unit_receiver_calls_settle, 1, {{unit_receiver_units, 0}}, {-1, 0}},
    {unit_receiver_calls_settle, 1, {{unit_receiver_units, 312}}, {-1, 0}},
    {unit_receiver_calls_settle, 1, {{unit_receiver_units, 624}}, {-1, 0}},
    {unit_receiver_calls_delta, 2, {{unit_receiver_driver, 0}, {-2, 0}}, {-1, 0}},
    {unit_receiver_calls_move, 2, {{unit_receiver_motion, 0}, {unit_receiver_units, 0}}, {-1, 0}},
    {unit_receiver_calls_settle, 1, {{unit_receiver_units, 0}}, {-1, 0}},
    {unit_receiver_calls_settle, 1, {{unit_receiver_units, 312}}, {-1, 0}},
    {unit_receiver_calls_settle, 1, {{unit_receiver_units, 624}}, {-1, 0}},
    {unit_receiver_calls_full, 2, {{-2, 0}, {unit_receiver_units, 624}}, {-1, 0}},
    {unit_receiver_calls_delta, 2, {{unit_receiver_driver, 0}, {-2, 0}}, {-1, 0}},
    {unit_receiver_calls_move, 2, {{unit_receiver_motion, 0}, {unit_receiver_units, 0}}, {-1, 0}},
    {unit_receiver_calls_settle, 1, {{unit_receiver_units, 0}}, {-1, 0}},
    {unit_receiver_calls_settle, 1, {{unit_receiver_units, 312}}, {-1, 0}},
    {unit_receiver_calls_settle, 1, {{unit_receiver_units, 624}}, {-1, 0}},
    {unit_receiver_calls_full, 2, {{-2, 0}, {unit_receiver_units, 0}}, {-1, 0}},
    {unit_receiver_calls_ground, 2, {{-2, 0}, {-2, 0}}, {-1, 0}},
    {unit_receiver_calls_move, 2, {{unit_receiver_motion, 0}, {unit_receiver_units, 0}}, {-1, 0}},
    {unit_receiver_calls_settle, 1, {{unit_receiver_units, 0}}, {-1, 0}},
    {unit_receiver_calls_settle, 1, {{unit_receiver_units, 312}}, {-1, 0}},
    {unit_receiver_calls_settle, 1, {{unit_receiver_units, 624}}, {-1, 0}},
    {unit_receiver_calls_full, 2, {{-2, 0}, {unit_receiver_units, 312}}, {-1, 0}},
    {unit_receiver_calls_fly, 2, {{-2, 0}, {-2, 0}}, {-1, 0}},
    {unit_receiver_calls_release, 1, {{-2, 0}}, {-1, 0}},
    {unit_receiver_calls_move, 2, {{unit_receiver_motion, 0}, {unit_receiver_units, 0}}, {-1, 0}},
    {unit_receiver_calls_settle, 1, {{unit_receiver_units, 0}}, {-1, 0}},
    {unit_receiver_calls_settle, 1, {{unit_receiver_units, 312}}, {-1, 0}},
    {unit_receiver_calls_settle, 1, {{unit_receiver_units, 624}}, {-1, 0}},
    {unit_receiver_calls_full, 2, {{-2, 0}, {unit_receiver_units, 624}}, {-1, 0}},
    {unit_receiver_calls_ground, 2, {{-2, 0}, {-2, 0}}, {-1, 0}},
    {unit_receiver_calls_move, 2, {{unit_receiver_motion, 0}, {unit_receiver_units, 0}}, {-1, 0}},
    {unit_receiver_calls_settle, 1, {{unit_receiver_units, 0}}, {-1, 0}},
    {unit_receiver_calls_settle, 1, {{unit_receiver_units, 312}}, {-1, 0}},
    {unit_receiver_calls_settle, 1, {{unit_receiver_units, 624}}, {-1, 0}},
    {unit_receiver_calls_full, 2, {{-2, 0}, {unit_receiver_units, 0}}, {-1, 0}},
    {unit_receiver_calls_ground, 2, {{-2, 0}, {-2, 0}}, {-1, 0}},
    {unit_receiver_calls_move, 2, {{unit_receiver_motion, 0}, {unit_receiver_units, 0}}, {-1, 0}},
    {unit_receiver_calls_settle, 1, {{unit_receiver_units, 0}}, {-1, 0}},
    {unit_receiver_calls_settle, 1, {{unit_receiver_units, 312}}, {-1, 0}},
    {unit_receiver_calls_settle, 1, {{unit_receiver_units, 624}}, {-1, 0}},
    {unit_receiver_calls_full, 2, {{-2, 0}, {unit_receiver_units, 312}}, {-1, 0}},
    {unit_receiver_calls_ground, 2, {{-2, 0}, {-2, 0}}, {-1, 0}},
    {unit_receiver_calls_settle, 1, {{unit_receiver_units, 312}}, {-1, 0}},
    {unit_receiver_calls_settle, 1, {{unit_receiver_units, 624}}, {-1, 0}},
    {unit_receiver_calls_full, 2, {{-2, 0}, {unit_receiver_units, 624}}, {-1, 0}},
    {unit_receiver_calls_delta, 2, {{unit_receiver_driver, 0}, {-2, 0}}, {-1, 0}},
    {unit_receiver_calls_ground, 2, {{-2, 0}, {-2, 0}}, {-1, 0}},
    {unit_receiver_calls_delta, 2, {{unit_receiver_driver, 0}, {-2, 0}}, {-1, 0}},
    {unit_receiver_calls_move, 2, {{unit_receiver_motion, 0}, {unit_receiver_units, 0}}, {-1, 0}},
    {unit_receiver_calls_settle, 1, {{unit_receiver_units, 0}}, {-1, 0}},
    {unit_receiver_calls_settle, 1, {{unit_receiver_units, 312}}, {-1, 0}},
    {unit_receiver_calls_settle, 1, {{unit_receiver_units, 624}}, {-1, 0}},
    {unit_receiver_calls_full, 2, {{-2, 0}, {unit_receiver_units, 0}}, {-1, 0}},
    {unit_receiver_calls_delta, 2, {{unit_receiver_driver, 0}, {-2, 0}}, {-1, 0}},
    {unit_receiver_calls_move, 2, {{unit_receiver_motion, 0}, {unit_receiver_units, 0}}, {-1, 0}},
    {unit_receiver_calls_settle, 1, {{unit_receiver_units, 0}}, {-1, 0}},
    {unit_receiver_calls_settle, 1, {{unit_receiver_units, 312}}, {-1, 0}},
    {unit_receiver_calls_settle, 1, {{unit_receiver_units, 624}}, {-1, 0}},
    {unit_receiver_calls_ground, 2, {{-2, 0}, {-2, 0}}, {-1, 0}},
    {unit_receiver_calls_move, 2, {{unit_receiver_motion, 0}, {unit_receiver_units, 0}}, {-1, 0}},
    {unit_receiver_calls_settle, 1, {{unit_receiver_units, 0}}, {-1, 0}},
    {unit_receiver_calls_settle, 1, {{unit_receiver_units, 312}}, {-1, 0}},
    {unit_receiver_calls_settle, 1, {{unit_receiver_units, 624}}, {-1, 0}},
    {unit_receiver_calls_full, 2, {{-2, 0}, {unit_receiver_units, 624}}, {-1, 0}},
};
// End of reference cases mjgghmkzgp.
// clang-format on

struct Calls {
    const UnitReceiverCase& row;
    KingdomsUnit* first{};
    uint32_t count{};

    void check(UnitReceiverCalled name, const KingdomsUnit* unit = nullptr) {
        OA_CHECK(count < row.call_count);
        if (count >= row.call_count)
            return;
        const auto& expected = unit_receiver_calls[row.first_call + count++];
        OA_CHECK(name == expected.called);
        if (unit) {
            const auto& arg = expected.arguments[name == unit_receiver_calls_settle ? 0 : 1];
            OA_CHECK(arg.buffer == unit_receiver_units);
            OA_CHECK(arg.offset == (unit - first) * static_cast<int64_t>(sizeof(KingdomsUnit)));
        }
    }
};

Calls& calls(void* context) {
    return *static_cast<Calls*>(context);
}

void check_receiver(const UnitReceiverCase& c) {
    auto game = std::make_unique<KingdomsGame>();
    game->unit_def_count = c.game_count;
    game->type_id_bits = c.game_bits;
    std::array<KingdomsUnitDef, 4> definitions{};
    definitions[2].trait_flags = c.defs_trait;
    std::array<KingdomsUnit, 4> units{};
    auto& player = game->players[0];
    player.occupied = c.sender_used;
    player.status = c.sender_role;
    player.body_tick = c.sender_tick;
    const auto ref = [&units](UnitReceiverRef field) -> oa_ref32 {
        if (field.buffer != unit_receiver_units)
            return 0;
        constexpr int64_t stride = sizeof(KingdomsUnit);
        OA_CHECK(field.offset >= 0 && field.offset % stride == 0);
        const auto slot = 1 + field.offset / stride;
        OA_CHECK(slot < static_cast<int64_t>(units.size()));
        return static_cast<oa_ref32>(slot);
    };
    player.units_begin = ref(c.sender_start);
    player.units_end = ref(c.sender_last);
    auto set = [&](size_t index,
                   uint16_t type,
                   UnitReceiverRef motion,
                   UnitReceiverRef seat,
                   uint32_t flags) {
        auto& unit = units[index];
        unit.type_index = type;
        unit.motion = motion.buffer == unit_receiver_motion;
        unit.seat = seat.buffer == unit_receiver_sender;
        unit.flags = flags;
    };
    set(1, c.units_type0, c.units_motion0, c.units_seat0, c.units_flags0);
    set(2, c.units_type1, c.units_motion1, c.units_seat1, c.units_flags1);
    set(3, c.units_type2, c.units_motion2, c.units_seat2, c.units_flags2);
    oa::kingdoms::sim::core::units::UnitEnv world{};
    world.game = game.get();
    world.units = units.data();
    world.unit_count = static_cast<int32_t>(units.size());
    world.defs = definitions.data();
    world.def_count = static_cast<int32_t>(definitions.size());
    KingdomsMatchSettings settings{};
    settings.unit_modulus = c.settings_modulus;
    const uint32_t words[]{
        c.stream_part0,
        c.stream_part1,
        c.stream_part2,
        c.stream_part3,
        c.stream_part4,
        c.stream_part5
    };
    std::array<uint8_t, sizeof words> bytes{};
    for (size_t i = 0; i < std::size(words); ++i)
        oa::base::bytes::store_le32(bytes.data() + i * sizeof(uint32_t), words[i]);
    Calls log{c, units.data() + 1};
    UnitStreamHooks hooks{};
    hooks.context = &log;
    hooks.delta = [](void* ctx, KingdomsUnit& unit, net::BitReader&) {
        OA_CHECK(unit.motion == 1);
        calls(ctx).check(unit_receiver_calls_delta);
    };
    hooks.ground = [](void* ctx, net::BitReader&) { calls(ctx).check(unit_receiver_calls_ground); };
    hooks.flyer = [](void* ctx, net::BitReader&) { calls(ctx).check(unit_receiver_calls_fly); };
    hooks.release_flyer = [](void* ctx) { calls(ctx).check(unit_receiver_calls_release); };
    hooks.move = [](void* ctx, KingdomsUnit& unit) {
        calls(ctx).check(unit_receiver_calls_move, &unit);
    };
    hooks.settle = [](void* ctx, KingdomsUnit& unit) {
        calls(ctx).check(unit_receiver_calls_settle, &unit);
    };
    hooks.full = [](void* ctx, KingdomsUnit& unit, net::BitReader&) {
        calls(ctx).check(unit_receiver_calls_full, &unit);
    };
    auto expected = player;
    for (uint32_t i = 0; i < c.change_count; ++i) {
        const auto& change = unit_receiver_changes[c.first_change + i];
        OA_CHECK(change.buffer == unit_receiver_sender && change.offset < sizeof expected);
        reinterpret_cast<uint8_t*>(&expected)[change.offset] = change.value;
    }
    OA_CHECK(net_apply_unit_state(world, &player, bytes, settings, hooks) == net::WireError::ok);
    OA_CHECK(log.count == c.call_count);
    OA_CHECK(std::memcmp(&player, &expected, sizeof player) == 0);
}

} // namespace

int main() {
    for (const auto& c : unit_receiver_cases)
        check_receiver(c);
    return oa::test::check_exit_status();
}
