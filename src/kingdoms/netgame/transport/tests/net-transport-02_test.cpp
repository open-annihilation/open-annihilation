// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/netgame/transport/condenser.hpp"
#include "oa/base/rand15.hpp"
#include "oa/test/check.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <span>

namespace {
namespace net = oa::netgame;
using oa::kingdoms::KingdomsGame;
using oa::kingdoms::oa_ref32;
using namespace oa::kingdoms::netgame::transport;

// clang-format off
// Reference cases, generated: set tnpnhjmmqx, 1 case. Do not edit by hand.
struct JoinSizeCase {
    uint8_t result{};
};
inline constexpr JoinSizeCase join_size_cases[] = {
    {21u},
};
// End of reference cases tnpnhjmmqx.

// Reference cases, generated: set znyxrxsymn, 7 cases. Do not edit by hand.
enum StageBuffer : int8_t { stage_state, stage_payload, stage_body, stage_larger };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct StageRef {
    int8_t buffer{};
    int64_t offset{};
};
struct StageCase {
    StageRef self{};
    StageRef source{};
    uint32_t length{};
    StageRef state_body{};
    uint32_t state_target{};
    uint8_t payload_start[4]{};
    uint8_t payload_tail[5]{};
    /// Index into stage_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into stage_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr StageCase stage_cases[] = {
    {{stage_state, 0}, {stage_payload, 0}, 0u, {stage_body, 0}, 15u, {10u, 23u, 36u, 49u}, {5u, 6u, 7u, 8u, 9u}, 0, 1, 0, 0},
    {{stage_state, 0}, {stage_payload, 0}, 3u, {stage_body, 0}, 15u, {10u, 23u, 36u, 49u}, {5u, 6u, 7u, 8u, 9u}, 1, 5, 0, 0},
    {{stage_state, 0}, {stage_payload, 0}, 2797u, {stage_body, 0}, 15u, {10u, 23u, 36u, 49u}, {5u, 6u, 7u, 8u, 9u}, 6, 8, 0, 0},
    {{stage_state, 0}, {stage_payload, 0}, 2798u, {stage_body, 0}, 15u, {10u, 23u, 36u, 49u}, {5u, 6u, 7u, 8u, 9u}, 14, 9, 0, 0},
    {{stage_state, 0}, {stage_payload, 0}, 2799u, {stage_body, 0}, 15u, {10u, 23u, 36u, 49u}, {5u, 6u, 7u, 8u, 9u}, 23, 10, 0, 0},
    {{stage_state, 0}, {stage_payload, 0}, 2800u, {stage_body, 0}, 15u, {10u, 23u, 36u, 49u}, {5u, 6u, 7u, 8u, 9u}, 33, 11, 0, 0},
    {{stage_state, 0}, {stage_payload, 0}, 2801u, {stage_body, 0}, 15u, {10u, 23u, 36u, 49u}, {5u, 6u, 7u, 8u, 9u}, 44, 13, 0, 3},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct StageChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr StageChange stage_changes[] = {
    {stage_state, 28, 0x01},
    {stage_state, 28, 0x01},
    {stage_state, 29, 0x03},
    {stage_body, 0, 0x0a},
    {stage_body, 1, 0x17},
    {stage_body, 2, 0x24},
    {stage_state, 28, 0x01},
    {stage_state, 29, 0xed},
    {stage_state, 30, 0x0a},
    {stage_body, 0, 0x0a},
    {stage_body, 1, 0x17},
    {stage_body, 2, 0x24},
    {stage_body, 3, 0x31},
    {stage_body, 2796, 0x05},
    {stage_state, 28, 0x01},
    {stage_state, 29, 0xee},
    {stage_state, 30, 0x0a},
    {stage_body, 0, 0x0a},
    {stage_body, 1, 0x17},
    {stage_body, 2, 0x24},
    {stage_body, 3, 0x31},
    {stage_body, 2796, 0x05},
    {stage_body, 2797, 0x06},
    {stage_state, 28, 0x01},
    {stage_state, 29, 0xef},
    {stage_state, 30, 0x0a},
    {stage_body, 0, 0x0a},
    {stage_body, 1, 0x17},
    {stage_body, 2, 0x24},
    {stage_body, 3, 0x31},
    {stage_body, 2796, 0x05},
    {stage_body, 2797, 0x06},
    {stage_body, 2798, 0x07},
    {stage_state, 28, 0x01},
    {stage_state, 29, 0xf0},
    {stage_state, 30, 0x0a},
    {stage_body, 0, 0x0a},
    {stage_body, 1, 0x17},
    {stage_body, 2, 0x24},
    {stage_body, 3, 0x31},
    {stage_body, 2796, 0x05},
    {stage_body, 2797, 0x06},
    {stage_body, 2798, 0x07},
    {stage_body, 2799, 0x08},
    {stage_state, 17, 0x28},
    {stage_state, 28, 0x01},
    {stage_state, 29, 0xf1},
    {stage_state, 30, 0x0a},
    {stage_larger, 0, 0x0a},
    {stage_larger, 1, 0x17},
    {stage_larger, 2, 0x24},
    {stage_larger, 3, 0x31},
    {stage_larger, 2796, 0x05},
    {stage_larger, 2797, 0x06},
    {stage_larger, 2798, 0x07},
    {stage_larger, 2799, 0x08},
    {stage_larger, 2800, 0x09},
};
enum StageCalled : uint8_t { stage_calls_release, stage_calls_allocate, stage_calls_message };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct StageCall {
    StageCalled called{};
    uint8_t argument_count{};
    StageRef arguments[4]{};
    StageRef result{};
};
inline constexpr StageCall stage_calls[] = {
    {stage_calls_release, 1, {{stage_body, 0}}, {-1, 0}},
    {stage_calls_allocate, 1, {{-1, 2801}}, {stage_larger, 0}},
    {stage_calls_message, 4, {{-2, 0}, {-3, 0}, {-1, 2800}, {-1, 2801}}, {-1, 0}},
};
// End of reference cases znyxrxsymn.

// Reference cases, generated: set prrpqgqrgk, 7 cases. Do not edit by hand.
enum SealBuffer : int8_t { seal_state, seal_session, seal_payload, seal_frame, seal_game, seal_options, seal_loss, seal_input };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SealRef {
    int8_t buffer{};
    int64_t offset{};
};
struct SealCase {
    SealRef self{};
    SealRef connection{};
    uint32_t sender{};
    SealRef state_staged{};
    SealRef state_wire{};
    uint8_t state_pending{};
    uint32_t state_length{};
    uint32_t state_target{};
    uint32_t game_stored{};
    SealRef options_loss{};
    uint8_t loss_enabled{};
    uint32_t loss_percent{};
    uint32_t input_seed{};
    SealRef match{};
    SealRef settings{};
    uint32_t guaranteed{};
    uint32_t result{};
    /// Index into seal_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into seal_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr SealCase seal_cases[] = {
    {{seal_state, 0}, {seal_session, 0}, 7u, {seal_payload, 0}, {seal_frame, 0}, 1u, 12u, 19u, 0u, {seal_loss, 0}, 1u, 0u, 20057u, {seal_game, 0}, {seal_options, 0}, 0u, 0u, 0, 17, 0, 2},
    {{seal_state, 0}, {seal_session, 0}, 7u, {seal_payload, 0}, {seal_frame, 0}, 1u, 13u, 19u, 0u, {seal_loss, 0}, 0u, 100u, 20057u, {seal_game, 0}, {seal_options, 0}, 0u, 0u, 17, 8, 2, 3},
    {{seal_state, 0}, {seal_session, 0}, 7u, {seal_payload, 0}, {seal_frame, 0}, 1u, 13u, 19u, 1u, {seal_loss, 0}, 1u, 100u, 20057u, {seal_game, 0}, {seal_options, 0}, 1u, 0u, 25, 18, 5, 3},
    {{seal_state, 0}, {seal_session, 0}, 7u, {seal_payload, 0}, {seal_frame, 0}, 1u, 4u, 19u, 0u, {seal_loss, 0}, 1u, 50u, 15040u, {seal_game, 0}, {seal_options, 0}, 0u, 0u, 43, 8, 8, 2},
    {{seal_state, 0}, {seal_session, 0}, 7u, {seal_payload, 0}, {seal_frame, 0}, 1u, 4u, 19u, 0u, {seal_loss, 0}, 1u, 50u, 5084u, {seal_game, 0}, {seal_options, 0}, 0u, 0u, 51, 8, 10, 3},
    {{seal_state, 0}, {seal_session, 0}, 7u, {seal_payload, 0}, {seal_frame, 0}, 1u, 2u, 19u, 0u, {seal_loss, 0}, 0u, 0u, 20057u, {seal_game, 0}, {seal_options, 0}, 0u, 2289500330u, 59, 5, 13, 1},
    {{seal_state, 0}, {seal_session, 0}, 42886u, {seal_payload, 0}, {seal_frame, 0}, 1u, 7u, 2812451230u, 0u, {seal_loss, 0}, 1u, 100u, 25404u, {seal_game, 0}, {seal_options, 0}, 0u, 0u, 64, 12, 14, 2},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SealChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr SealChange seal_changes[] = {
    {seal_state, 28, 0x00},
    {seal_state, 29, 0x00},
    {seal_frame, 0, 0x03},
    {seal_frame, 1, 0x9e},
    {seal_frame, 2, 0x03},
    {seal_frame, 3, 0x62},
    {seal_frame, 4, 0x65},
    {seal_frame, 5, 0x64},
    {seal_frame, 6, 0x67},
    {seal_frame, 7, 0x66},
    {seal_frame, 8, 0x69},
    {seal_frame, 9, 0x68},
    {seal_frame, 10, 0x6b},
    {seal_frame, 11, 0x6a},
    {seal_frame, 12, 0x61},
    {seal_frame, 13, 0x61},
    {seal_frame, 14, 0x61},
    {seal_state, 28, 0x00},
    {seal_state, 29, 0x00},
    {seal_frame, 0, 0x04},
    {seal_frame, 1, 0x8f},
    {seal_frame, 3, 0x05},
    {seal_frame, 4, 0x65},
    {seal_frame, 5, 0x1f},
    {seal_frame, 6, 0x06},
    {seal_state, 28, 0x00},
    {seal_state, 29, 0x00},
    {seal_frame, 0, 0x03},
    {seal_frame, 1, 0x0b},
    {seal_frame, 2, 0x04},
    {seal_frame, 3, 0x62},
    {seal_frame, 4, 0x65},
    {seal_frame, 5, 0x64},
    {seal_frame, 6, 0x67},
    {seal_frame, 7, 0x66},
    {seal_frame, 8, 0x69},
    {seal_frame, 9, 0x68},
    {seal_frame, 10, 0x6b},
    {seal_frame, 11, 0x6a},
    {seal_frame, 12, 0x6d},
    {seal_frame, 13, 0x61},
    {seal_frame, 14, 0x61},
    {seal_frame, 15, 0x61},
    {seal_state, 28, 0x00},
    {seal_state, 29, 0x00},
    {seal_frame, 0, 0x03},
    {seal_frame, 1, 0x62},
    {seal_frame, 3, 0x62},
    {seal_frame, 4, 0x61},
    {seal_frame, 5, 0x61},
    {seal_frame, 6, 0x61},
    {seal_state, 28, 0x00},
    {seal_state, 29, 0x00},
    {seal_frame, 0, 0x03},
    {seal_frame, 1, 0x62},
    {seal_frame, 3, 0x62},
    {seal_frame, 4, 0x61},
    {seal_frame, 5, 0x61},
    {seal_frame, 6, 0x61},
    {seal_state, 28, 0x00},
    {seal_state, 29, 0x00},
    {seal_frame, 0, 0x03},
    {seal_frame, 3, 0x61},
    {seal_frame, 4, 0x61},
    {seal_state, 28, 0x00},
    {seal_state, 29, 0x00},
    {seal_frame, 0, 0x03},
    {seal_frame, 1, 0x92},
    {seal_frame, 2, 0x01},
    {seal_frame, 3, 0x62},
    {seal_frame, 4, 0x65},
    {seal_frame, 5, 0x64},
    {seal_frame, 6, 0x67},
    {seal_frame, 7, 0x61},
    {seal_frame, 8, 0x61},
    {seal_frame, 9, 0x61},
};
enum SealCalled : uint8_t { seal_calls_compress, seal_calls_roll, seal_calls_send, seal_calls_datagram };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SealCall {
    SealCalled called{};
    uint8_t argument_count{};
    SealRef arguments[5]{};
    SealRef result{};
};
inline constexpr SealCall seal_calls[] = {
    {seal_calls_send, 5, {{seal_session, 0}, {-1, 7}, {-1, 19}, {seal_frame, 0}, {-1, 15}}, {-1, 0}},
    {seal_calls_datagram, 3, {{-1, 15}, {-1, 15}, {-1, 1}}, {-1, 0}},
    {seal_calls_compress, 3, {{seal_frame, 3}, {seal_payload, 0}, {-1, 13}}, {-1, 7}},
    {seal_calls_send, 5, {{seal_session, 0}, {-1, 7}, {-1, 19}, {seal_frame, 0}, {-1, 10}}, {-1, 0}},
    {seal_calls_datagram, 3, {{-1, 16}, {-1, 10}, {-1, 1}}, {-1, 0}},
    {seal_calls_compress, 3, {{seal_frame, 3}, {seal_payload, 0}, {-1, 13}}, {-1, 7}},
    {seal_calls_send, 5, {{seal_session, 0}, {-1, 7}, {-1, 19}, {seal_frame, 0}, {-1, 16}}, {-1, 0}},
    {seal_calls_datagram, 3, {{-1, 16}, {-1, 16}, {-1, 1}}, {-1, 0}},
    {seal_calls_roll, 0, {}, {-1, 16384}},
    {seal_calls_datagram, 3, {{-1, 7}, {-1, 7}, {-1, 1}}, {-1, 0}},
    {seal_calls_roll, 0, {}, {-1, 16640}},
    {seal_calls_send, 5, {{seal_session, 0}, {-1, 7}, {-1, 19}, {seal_frame, 0}, {-1, 7}}, {-1, 0}},
    {seal_calls_datagram, 3, {{-1, 7}, {-1, 7}, {-1, 1}}, {-1, 0}},
    {seal_calls_send, 5, {{seal_session, 0}, {-1, 7}, {-1, 19}, {seal_frame, 0}, {-1, 5}}, {-1, 2289500330}},
    {seal_calls_roll, 0, {}, {-1, 17461}},
    {seal_calls_datagram, 3, {{-1, 10}, {-1, 10}, {-1, 1}}, {-1, 0}},
};
// End of reference cases prrpqgqrgk.

// Reference cases, generated: set qzxrxjkznx, 13 cases. Do not edit by hand.
enum UnpackBuffer : int8_t { unpack_state, unpack_session, unpack_decoded, unpack_packet, unpack_size, unpack_input };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct UnpackRef {
    int8_t buffer{};
    int64_t offset{};
};
struct UnpackCase {
    UnpackRef self{};
    UnpackRef connection{};
    UnpackRef out{};
    UnpackRef length{};
    UnpackRef state_decoded{};
    uint32_t state_pending{};
    uint32_t state_length{};
    uint32_t session_sender{};
    uint8_t packet_wire[10]{};
    uint32_t size_capacity{};
    uint32_t input_length{};
    uint32_t result{};
    /// Index into unpack_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into unpack_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr UnpackCase unpack_cases[] = {
    {{unpack_state, 0}, {unpack_session, 0}, {unpack_packet, 0}, {unpack_size, 0}, {unpack_decoded, 0}, 0u, 0u, 7u, {3u, 15u, 0u, 15u, 2u, 3u, 4u, 0u, 0u, 0u}, 16u, 7u, 0u, 0, 10, 0, 2},
    {{unpack_state, 0}, {unpack_session, 0}, {unpack_packet, 0}, {unpack_size, 0}, {unpack_decoded, 0}, 0u, 0u, 7u, {3u, 13u, 0u, 15u, 2u, 3u, 4u, 0u, 0u, 0u}, 16u, 7u, 2289500350u, 10, 2, 2, 2},
    {{unpack_state, 0}, {unpack_session, 0}, {unpack_packet, 0}, {unpack_size, 0}, {unpack_decoded, 0}, 0u, 0u, 7u, {3u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 16u, 3u, 2289500350u, 12, 1, 4, 2},
    {{unpack_state, 0}, {unpack_session, 0}, {unpack_packet, 0}, {unpack_size, 0}, {unpack_decoded, 0}, 0u, 0u, 0u, {3u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 16u, 3u, 0u, 13, 1, 6, 1},
    {{unpack_state, 0}, {unpack_session, 0}, {unpack_packet, 0}, {unpack_size, 0}, {unpack_decoded, 0}, 0u, 0u, 7u, {47u, 17u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 16u, 2u, 0u, 14, 1, 7, 2},
    {{unpack_state, 0}, {unpack_session, 0}, {unpack_packet, 0}, {unpack_size, 0}, {unpack_decoded, 0}, 0u, 0u, 7u, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 16u, 0u, 0u, 15, 1, 9, 2},
    {{unpack_state, 0}, {unpack_session, 0}, {unpack_packet, 0}, {unpack_size, 0}, {unpack_decoded, 0}, 0u, 0u, 7u, {4u, 143u, 0u, 5u, 101u, 31u, 6u, 0u, 0u, 0u}, 10u, 10u, 2289500190u, 16, 20, 11, 4},
    {{unpack_state, 0}, {unpack_session, 0}, {unpack_packet, 0}, {unpack_size, 0}, {unpack_decoded, 0}, 0u, 0u, 7u, {4u, 143u, 0u, 5u, 101u, 31u, 6u, 0u, 0u, 0u}, 16u, 10u, 0u, 36, 28, 15, 3},
    {{unpack_state, 0}, {unpack_session, 0}, {unpack_packet, 0}, {unpack_size, 0}, {unpack_decoded, 0}, 1u, 4u, 7u, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 2u, 0u, 2289500190u, 64, 1, 18, 1},
    {{unpack_state, 0}, {unpack_session, 0}, {unpack_packet, 0}, {unpack_size, 0}, {unpack_decoded, 0}, 1u, 4u, 7u, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 4u, 0u, 0u, 65, 5, 19, 0},
    {{unpack_state, 0}, {unpack_session, 0}, {unpack_packet, 0}, {unpack_size, 0}, {unpack_decoded, 0}, 0u, 0u, 7u, {3u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 16u, 0u, 2289500350u, 70, 1, 19, 2},
    {{unpack_state, 0}, {unpack_session, 0}, {unpack_packet, 0}, {unpack_size, 0}, {unpack_decoded, 0}, 0u, 0u, 7u, {4u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 16u, 0u, 2289500350u, 71, 1, 21, 2},
    {{unpack_state, 0}, {unpack_session, 0}, {unpack_packet, 0}, {unpack_size, 0}, {unpack_decoded, 0}, 0u, 0u, 7u, {45u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 16u, 0u, 0u, 72, 1, 23, 2},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct UnpackChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr UnpackChange unpack_changes[] = {
    {unpack_state, 12, 0x04},
    {unpack_decoded, 0, 0x0c},
    {unpack_decoded, 1, 0x02},
    {unpack_decoded, 2, 0x03},
    {unpack_decoded, 3, 0x04},
    {unpack_packet, 0, 0x0c},
    {unpack_packet, 1, 0x02},
    {unpack_packet, 2, 0x03},
    {unpack_packet, 3, 0x04},
    {unpack_size, 0, 0x04},
    {unpack_packet, 3, 0x0c},
    {unpack_size, 0, 0x07},
    {unpack_size, 0, 0x03},
    {unpack_size, 0, 0x03},
    {unpack_size, 0, 0x02},
    {unpack_size, 0, 0x00},
    {unpack_state, 8, 0x01},
    {unpack_state, 12, 0x0d},
    {unpack_decoded, 0, 0x61},
    {unpack_decoded, 1, 0x61},
    {unpack_decoded, 2, 0x61},
    {unpack_decoded, 3, 0x61},
    {unpack_decoded, 4, 0x61},
    {unpack_decoded, 5, 0x61},
    {unpack_decoded, 6, 0x61},
    {unpack_decoded, 7, 0x61},
    {unpack_decoded, 8, 0x61},
    {unpack_decoded, 9, 0x61},
    {unpack_decoded, 10, 0x61},
    {unpack_decoded, 11, 0x61},
    {unpack_decoded, 12, 0x61},
    {unpack_packet, 3, 0x06},
    {unpack_packet, 4, 0x61},
    {unpack_packet, 5, 0x1a},
    {unpack_packet, 6, 0x00},
    {unpack_size, 0, 0x0d},
    {unpack_state, 12, 0x0d},
    {unpack_decoded, 0, 0x61},
    {unpack_decoded, 1, 0x61},
    {unpack_decoded, 2, 0x61},
    {unpack_decoded, 3, 0x61},
    {unpack_decoded, 4, 0x61},
    {unpack_decoded, 5, 0x61},
    {unpack_decoded, 6, 0x61},
    {unpack_decoded, 7, 0x61},
    {unpack_decoded, 8, 0x61},
    {unpack_decoded, 9, 0x61},
    {unpack_decoded, 10, 0x61},
    {unpack_decoded, 11, 0x61},
    {unpack_decoded, 12, 0x61},
    {unpack_packet, 0, 0x61},
    {unpack_packet, 1, 0x61},
    {unpack_packet, 2, 0x61},
    {unpack_packet, 3, 0x61},
    {unpack_packet, 4, 0x61},
    {unpack_packet, 5, 0x61},
    {unpack_packet, 6, 0x61},
    {unpack_packet, 7, 0x61},
    {unpack_packet, 8, 0x61},
    {unpack_packet, 9, 0x61},
    {unpack_packet, 10, 0x61},
    {unpack_packet, 11, 0x61},
    {unpack_packet, 12, 0x61},
    {unpack_size, 0, 0x0d},
    {unpack_size, 0, 0x04},
    {unpack_state, 8, 0x00},
    {unpack_packet, 0, 0x10},
    {unpack_packet, 1, 0x20},
    {unpack_packet, 2, 0x30},
    {unpack_packet, 3, 0x40},
    {unpack_size, 0, 0x00},
    {unpack_size, 0, 0x00},
    {unpack_size, 0, 0x00},
};
enum UnpackCalled : uint8_t { unpack_calls_receive, unpack_calls_datagram, unpack_calls_message, unpack_calls_expand };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct UnpackCall {
    UnpackCalled called{};
    uint8_t argument_count{};
    UnpackRef arguments[4]{};
    UnpackRef result{};
};
inline constexpr UnpackCall unpack_calls[] = {
    {unpack_calls_receive, 3, {{unpack_session, 0}, {unpack_packet, 0}, {unpack_size, 0}}, {-1, 0}},
    {unpack_calls_datagram, 3, {{-1, 7}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {unpack_calls_receive, 3, {{unpack_session, 0}, {unpack_packet, 0}, {unpack_size, 0}}, {-1, 0}},
    {unpack_calls_datagram, 3, {{-1, 7}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {unpack_calls_receive, 3, {{unpack_session, 0}, {unpack_packet, 0}, {unpack_size, 0}}, {-1, 0}},
    {unpack_calls_datagram, 3, {{-1, 3}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {unpack_calls_receive, 3, {{unpack_session, 0}, {unpack_packet, 0}, {unpack_size, 0}}, {-1, 0}},
    {unpack_calls_receive, 3, {{unpack_session, 0}, {unpack_packet, 0}, {unpack_size, 0}}, {-1, 0}},
    {unpack_calls_datagram, 3, {{-1, 2}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {unpack_calls_receive, 3, {{unpack_session, 0}, {unpack_packet, 0}, {unpack_size, 0}}, {-1, 0}},
    {unpack_calls_datagram, 3, {{-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {unpack_calls_receive, 3, {{unpack_session, 0}, {unpack_packet, 0}, {unpack_size, 0}}, {-1, 0}},
    {unpack_calls_datagram, 3, {{-1, 10}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {unpack_calls_expand, 2, {{unpack_decoded, 0}, {unpack_packet, 3}}, {-1, 13}},
    {unpack_calls_message, 4, {{-2, 0}, {-3, 0}, {-1, 13}, {-1, 10}}, {-1, 0}},
    {unpack_calls_receive, 3, {{unpack_session, 0}, {unpack_packet, 0}, {unpack_size, 0}}, {-1, 0}},
    {unpack_calls_datagram, 3, {{-1, 10}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {unpack_calls_expand, 2, {{unpack_decoded, 0}, {unpack_packet, 3}}, {-1, 13}},
    {unpack_calls_message, 4, {{-2, 0}, {-3, 0}, {-1, 4}, {-1, 2}}, {-1, 0}},
    {unpack_calls_receive, 3, {{unpack_session, 0}, {unpack_packet, 0}, {unpack_size, 0}}, {-1, 0}},
    {unpack_calls_datagram, 3, {{-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {unpack_calls_receive, 3, {{unpack_session, 0}, {unpack_packet, 0}, {unpack_size, 0}}, {-1, 0}},
    {unpack_calls_datagram, 3, {{-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {unpack_calls_receive, 3, {{unpack_session, 0}, {unpack_packet, 0}, {unpack_size, 0}}, {-1, 0}},
    {unpack_calls_datagram, 3, {{-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
};
// End of reference cases qzxrxjkznx.

// Reference cases, generated: set pvgywttvjs, 11 cases. Do not edit by hand.
enum PumpBuffer : int8_t { pump_game, pump_packet, pump_input };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PumpRef {
    int8_t buffer{};
    int64_t offset{};
};
struct PumpCase {
    uint32_t game_capacity{};
    PumpRef game_packet{};
    uint8_t game_enabled{};
    uint8_t packet_body[4]{};
    uint32_t input_length{};
    PumpRef match{};
    uint32_t framed{};
    uint32_t result{};
    /// Index into pump_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into pump_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr PumpCase pump_cases[] = {
    {4u, {pump_packet, 0}, 1u, {45u, 2u, 3u, 4u}, 0u, {pump_game, 0}, 0u, 1u, 0, 0, 0, 3},
    {1u, {pump_packet, 0}, 1u, {20u, 2u, 3u, 4u}, 1u, {pump_game, 0}, 0u, 1u, 0, 0, 3, 3},
    {4u, {pump_packet, 0}, 2u, {46u, 2u, 3u, 4u}, 4u, {pump_game, 0}, 0u, 0u, 0, 0, 6, 0},
    {4u, {pump_packet, 0}, 1u, {46u, 2u, 3u, 4u}, 4u, {pump_game, 0}, 0u, 1u, 0, 0, 6, 3},
    {4u, {pump_packet, 0}, 3u, {47u, 2u, 3u, 4u}, 4u, {pump_game, 0}, 1u, 1u, 0, 0, 9, 2},
    {1u, {pump_packet, 0}, 1u, {46u, 2u, 3u, 4u}, 4u, {pump_game, 0}, 1u, 1u, 0, 1, 11, 4},
    {2u, {pump_packet, 0}, 1u, {46u, 2u, 3u, 4u}, 4u, {pump_game, 0}, 0u, 1u, 1, 1, 15, 5},
    {4u, {pump_packet, 0}, 1u, {46u, 2u, 3u, 4u}, 4u, {pump_game, 0}, 0u, 0u, 2, 0, 20, 1},
    {4u, {pump_packet, 0}, 1u, {46u, 2u, 3u, 4u}, 4u, {pump_game, 0}, 1u, 0u, 2, 0, 21, 1},
    {4u, {pump_packet, 0}, 1u, {1u, 2u, 3u, 4u}, 4u, {pump_game, 0}, 0u, 1u, 2, 0, 22, 3},
    {4u, {pump_packet, 0}, 1u, {2u, 2u, 3u, 4u}, 4u, {pump_game, 0}, 0u, 1u, 2, 0, 25, 3},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PumpChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr PumpChange pump_changes[] = {
    {pump_game, 12384, 0x04},
    {pump_game, 12384, 0x04},
};
enum PumpCalled : uint8_t { pump_calls_direct, pump_calls_framed, pump_calls_grow, pump_calls_record, pump_calls_datagram };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct PumpCall {
    PumpCalled called{};
    uint8_t argument_count{};
    PumpRef arguments[4]{};
    PumpRef result{};
};
inline constexpr PumpCall pump_calls[] = {
    {pump_calls_direct, 3, {{pump_game, 95848}, {pump_packet, 0}, {-2, 0}}, {-1, 0}},
    {pump_calls_record, 3, {{-1, 45}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {pump_calls_datagram, 3, {{-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {pump_calls_direct, 3, {{pump_game, 95848}, {pump_packet, 0}, {-2, 0}}, {-1, 0}},
    {pump_calls_record, 3, {{-1, 20}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {pump_calls_datagram, 3, {{-1, 1}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {pump_calls_direct, 3, {{pump_game, 95848}, {pump_packet, 0}, {-2, 0}}, {-1, 0}},
    {pump_calls_record, 3, {{-1, 46}, {-1, 4}, {-1, 0}}, {-1, 0}},
    {pump_calls_datagram, 3, {{-1, 4}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {pump_calls_framed, 4, {{-3, 0}, {pump_game, 95848}, {pump_packet, 0}, {-2, 0}}, {-1, 0}},
    {pump_calls_record, 3, {{-1, 47}, {-1, 4}, {-1, 0}}, {-1, 0}},
    {pump_calls_framed, 4, {{-3, 0}, {pump_game, 95848}, {pump_packet, 0}, {-2, 0}}, {-1, 2289500190}},
    {pump_calls_grow, 3, {{pump_packet, 0}, {-3, 0}, {-1, 4}}, {pump_packet, 0}},
    {pump_calls_framed, 4, {{-3, 0}, {pump_game, 95848}, {pump_packet, 0}, {-2, 0}}, {-1, 0}},
    {pump_calls_record, 3, {{-1, 46}, {-1, 4}, {-1, 0}}, {-1, 0}},
    {pump_calls_direct, 3, {{pump_game, 95848}, {pump_packet, 0}, {-2, 0}}, {-1, 2289500190}},
    {pump_calls_grow, 3, {{pump_packet, 0}, {-3, 0}, {-1, 4}}, {pump_packet, 0}},
    {pump_calls_direct, 3, {{pump_game, 95848}, {pump_packet, 0}, {-2, 0}}, {-1, 0}},
    {pump_calls_record, 3, {{-1, 46}, {-1, 4}, {-1, 0}}, {-1, 0}},
    {pump_calls_datagram, 3, {{-1, 4}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {pump_calls_direct, 3, {{pump_game, 95848}, {pump_packet, 0}, {-2, 0}}, {-1, 2289500350}},
    {pump_calls_framed, 4, {{-3, 0}, {pump_game, 95848}, {pump_packet, 0}, {-2, 0}}, {-1, 2289500330}},
    {pump_calls_direct, 3, {{pump_game, 95848}, {pump_packet, 0}, {-2, 0}}, {-1, 0}},
    {pump_calls_record, 3, {{-1, 1}, {-1, 4}, {-1, 0}}, {-1, 0}},
    {pump_calls_datagram, 3, {{-1, 4}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {pump_calls_direct, 3, {{pump_game, 95848}, {pump_packet, 0}, {-2, 0}}, {-1, 0}},
    {pump_calls_record, 3, {{-1, 2}, {-1, 4}, {-1, 0}}, {-1, 0}},
    {pump_calls_datagram, 3, {{-1, 4}, {-1, 0}, {-1, 0}}, {-1, 0}},
};
// End of reference cases pvgywttvjs.

// Reference cases, generated: set tmmwxmsszn, 11 cases. Do not edit by hand.
enum TotalsBuffer : int8_t { totals_game, totals_packet, totals_input };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct TotalsRef {
    int8_t buffer{};
    int64_t offset{};
};
struct TotalsCase {
    uint32_t game_capacity{};
    TotalsRef game_packet{};
    uint8_t game_enabled{};
    uint8_t packet_body[4]{};
    uint32_t input_length{};
    TotalsRef match{};
    uint32_t framed{};
    uint32_t records{};
    uint32_t bytes{};
    uint32_t datagrams{};
    uint32_t wire{};
    uint32_t first_type_count{};
    uint32_t first_type_bytes{};
    uint32_t single_byte_type_count{};
    uint32_t single_byte_type_bytes{};
    uint32_t previous_type_count{};
    uint32_t previous_type_bytes{};
    uint32_t last_type_count{};
    uint32_t last_type_bytes{};
    uint32_t result{};
    bool records_written{};
    uint32_t records_after{};
    bool bytes_written{};
    uint32_t bytes_after{};
    bool datagrams_written{};
    uint32_t datagrams_after{};
    bool wire_written{};
    uint32_t wire_after{};
    bool first_type_count_written{};
    uint32_t first_type_count_after{};
    bool first_type_bytes_written{};
    uint32_t first_type_bytes_after{};
    bool single_byte_type_count_written{};
    uint32_t single_byte_type_count_after{};
    bool single_byte_type_bytes_written{};
    uint32_t single_byte_type_bytes_after{};
    bool previous_type_count_written{};
    uint32_t previous_type_count_after{};
    bool previous_type_bytes_written{};
    uint32_t previous_type_bytes_after{};
    bool last_type_count_written{};
    uint32_t last_type_count_after{};
    bool last_type_bytes_written{};
    uint32_t last_type_bytes_after{};
    /// Index into totals_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into totals_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr TotalsCase totals_cases[] = {
    {4u, {totals_packet, 0}, 1u, {45u, 2u, 3u, 4u}, 0u, {totals_game, 0}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, true, 1u, false, 0, true, 1u, false, 0, false, 0, false, 0, false, 0, false, 0, true, 1u, false, 0, false, 0, false, 0, 0, 0, 0, 1},
    {1u, {totals_packet, 0}, 1u, {20u, 2u, 3u, 4u}, 1u, {totals_game, 0}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, true, 1u, true, 1u, true, 1u, true, 1u, false, 0, false, 0, true, 1u, true, 1u, false, 0, false, 0, false, 0, false, 0, 0, 0, 1, 1},
    {4u, {totals_packet, 0}, 2u, {46u, 2u, 3u, 4u}, 4u, {totals_game, 0}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, 0, 0, 2, 0},
    {4u, {totals_packet, 0}, 1u, {46u, 2u, 3u, 4u}, 4u, {totals_game, 0}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, true, 1u, true, 4u, true, 1u, true, 4u, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, true, 1u, true, 4u, 0, 0, 2, 1},
    {4u, {totals_packet, 0}, 3u, {47u, 2u, 3u, 4u}, 4u, {totals_game, 0}, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, true, 1u, true, 4u, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, 0, 0, 3, 1},
    {1u, {totals_packet, 0}, 1u, {46u, 2u, 3u, 4u}, 4u, {totals_game, 0}, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, true, 1u, true, 4u, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, true, 1u, true, 4u, 0, 1, 4, 3},
    {2u, {totals_packet, 0}, 1u, {46u, 2u, 3u, 4u}, 4u, {totals_game, 0}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, true, 1u, true, 4u, true, 1u, true, 4u, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, true, 1u, true, 4u, 1, 1, 7, 3},
    {4u, {totals_packet, 0}, 1u, {46u, 2u, 3u, 4u}, 4u, {totals_game, 0}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, 2, 0, 10, 1},
    {4u, {totals_packet, 0}, 1u, {46u, 2u, 3u, 4u}, 4u, {totals_game, 0}, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, 2, 0, 11, 1},
    {4u, {totals_packet, 0}, 1u, {1u, 2u, 3u, 4u}, 4u, {totals_game, 0}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, true, 1u, true, 4u, true, 1u, true, 4u, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, 2, 0, 12, 1},
    {4u, {totals_packet, 0}, 1u, {2u, 2u, 3u, 4u}, 4u, {totals_game, 0}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 1u, true, 1u, true, 4u, true, 1u, true, 4u, true, 1u, true, 4u, false, 0, false, 0, false, 0, false, 0, false, 0, false, 0, 2, 0, 13, 1},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct TotalsChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr TotalsChange totals_changes[] = {
    {totals_game, 12384, 0x04},
    {totals_game, 12384, 0x04},
};
enum TotalsCalled : uint8_t { totals_calls_direct, totals_calls_framed, totals_calls_grow };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct TotalsCall {
    TotalsCalled called{};
    uint8_t argument_count{};
    TotalsRef arguments[4]{};
    TotalsRef result{};
};
inline constexpr TotalsCall totals_calls[] = {
    {totals_calls_direct, 3, {{totals_game, 95848}, {totals_packet, 0}, {-2, 0}}, {-1, 0}},
    {totals_calls_direct, 3, {{totals_game, 95848}, {totals_packet, 0}, {-2, 0}}, {-1, 0}},
    {totals_calls_direct, 3, {{totals_game, 95848}, {totals_packet, 0}, {-2, 0}}, {-1, 0}},
    {totals_calls_framed, 4, {{-3, 0}, {totals_game, 95848}, {totals_packet, 0}, {-2, 0}}, {-1, 0}},
    {totals_calls_framed, 4, {{-3, 0}, {totals_game, 95848}, {totals_packet, 0}, {-2, 0}}, {-1, 2289500190}},
    {totals_calls_grow, 3, {{totals_packet, 0}, {-3, 0}, {-1, 4}}, {totals_packet, 0}},
    {totals_calls_framed, 4, {{-3, 0}, {totals_game, 95848}, {totals_packet, 0}, {-2, 0}}, {-1, 0}},
    {totals_calls_direct, 3, {{totals_game, 95848}, {totals_packet, 0}, {-2, 0}}, {-1, 2289500190}},
    {totals_calls_grow, 3, {{totals_packet, 0}, {-3, 0}, {-1, 4}}, {totals_packet, 0}},
    {totals_calls_direct, 3, {{totals_game, 95848}, {totals_packet, 0}, {-2, 0}}, {-1, 0}},
    {totals_calls_direct, 3, {{totals_game, 95848}, {totals_packet, 0}, {-2, 0}}, {-1, 2289500350}},
    {totals_calls_framed, 4, {{-3, 0}, {totals_game, 95848}, {totals_packet, 0}, {-2, 0}}, {-1, 2289500330}},
    {totals_calls_direct, 3, {{totals_game, 95848}, {totals_packet, 0}, {-2, 0}}, {-1, 0}},
    {totals_calls_direct, 3, {{totals_game, 95848}, {totals_packet, 0}, {-2, 0}}, {-1, 0}},
};
// End of reference cases tmmwxmsszn.

// clang-format on

/// Holds the condenser fields changed by the cases. References occupy one word.
#pragma pack(push, 1)

struct FrameImage {
    oa_ref32 decoded{};
    uint32_t reserved{};
    uint32_t held{};
    uint32_t decoded_size{};
    oa_ref32 body{};
    oa_ref32 work{};
    oa_ref32 frame{};
    uint8_t pending{};
    uint32_t staged_size{};
    uint32_t target{};
};

#pragma pack(pop)
static_assert(sizeof(FrameImage) == 37);
static_assert(offsetof(FrameImage, held) == 8);
static_assert(offsetof(FrameImage, decoded_size) == 12);
static_assert(offsetof(FrameImage, pending) == 28);
static_assert(offsetof(FrameImage, staged_size) == 29);

/// Applies the recorded changes to a zero-filled buffer or its initial contents.
template <class Image, class Changes, class Case>
void apply_changes(Image& image, int8_t buffer, const Changes& changes, const Case& sample) {
    auto bytes = std::as_writable_bytes(std::span{&image, 1});
    for (const auto& change :
         std::span{changes}.subspan(sample.first_change, sample.change_count)) {
        if (change.buffer == buffer) {
            OA_CHECK(change.offset < bytes.size());
            if (change.offset < bytes.size())
                bytes[change.offset] = std::byte{change.value};
        }
    }
}

/// Checks both sides of the frame limit, including the three bytes reserved for the header.
void check_staging() {
    for (const auto& sample : stage_cases) {
        net::Condenser condenser{};
        std::array<uint8_t, 2801> payload{};
        std::copy_n(sample.payload_start, 4, payload.begin());
        std::copy_n(sample.payload_tail, 5, payload.end() - 5);
        FrameImage image{};
        apply_changes(image, stage_state, stage_changes, sample);
        std::array<uint8_t, 2801> expected{};
        apply_changes(
            expected, sample.call_count ? stage_larger : stage_body, stage_changes, sample
        );
        OA_CHECK(image.pending == 1);
        OA_CHECK(image.staged_size == sample.length);
        OA_CHECK(std::equal(expected.begin(), expected.begin() + sample.length, payload.begin()));
        if (sample.call_count) {
            const auto calls = std::span{stage_calls}.subspan(sample.first_call, sample.call_count);
            OA_CHECK(calls.size() == 3);
            OA_CHECK(calls[0].called == stage_calls_release);
            OA_CHECK(calls[1].called == stage_calls_allocate);
            OA_CHECK(calls[1].arguments[0].offset == sample.length);
            OA_CHECK(calls[2].called == stage_calls_message);
        }
        const bool staged = net_grow_datagram_buffer(
            condenser, sample.state_target, std::span{payload}.first(sample.length)
        );
        if (sample.length > 2797) {
            // The shared frame cannot carry these staged bodies.
            OA_CHECK(!staged);
            OA_CHECK(condenser.staged_length == 0);
            OA_CHECK(condenser.target_id == 0);
            OA_CHECK(condenser.staged[0] == 0);
        } else {
            OA_CHECK(staged);
            OA_CHECK(condenser.staged_length == image.staged_size);
            OA_CHECK(condenser.target_id == sample.state_target);
            OA_CHECK(
                std::equal(
                    std::begin(condenser.staged), std::end(condenser.staged), expected.begin()
                )
            );
        }
    }
}

struct SendCapture {
    std::array<uint8_t, 16> bytes{};
    uint32_t from{}, to{}, flags{}, size{}, result{};
    int calls{};
};

/// Captures the frame before its staging is cleared.
uint32_t send_frame(
    void* context, uint32_t from, uint32_t to, uint32_t flags, const uint8_t* bytes, uint32_t size
) {
    auto& sent = *static_cast<SendCapture*>(context);
    ++sent.calls;
    sent.from = from;
    sent.to = to;
    sent.flags = flags;
    sent.size = size;
    OA_CHECK(size <= sent.bytes.size());
    if (size <= sent.bytes.size())
        std::copy_n(bytes, size, sent.bytes.begin());
    return sent.result;
}

/// Checks the compression switch, guaranteed delivery, both sides of a loss roll and a send error.
void check_send() {
    for (const auto& sample : seal_cases) {
        net::Condenser condenser{};
        net::TrafficStats stats{};
        std::array<uint8_t, 13> payload{};
        payload.fill(0x61);
        OA_CHECK(net_grow_datagram_buffer(
            condenser, sample.state_target, std::span{payload}.first(sample.state_length)
        ));
        SendCapture sent{};
        const net::NetTransport wire{&sent, send_frame, nullptr};
        oa::base::rand15::rand15_seed(sample.input_seed);
        auto expected_seed = sample.input_seed;
        const SealCall* send = nullptr;
        const SealCall* count = nullptr;
        for (const auto& call :
             std::span{seal_calls}.subspan(sample.first_call, sample.call_count)) {
            if (call.called == seal_calls_roll) {
                OA_CHECK(oa::base::rand15::rand15_step(&expected_seed) == call.result.offset);
            } else if (call.called == seal_calls_send) {
                send = &call;
                sent.result = static_cast<uint32_t>(call.result.offset);
            } else if (call.called == seal_calls_datagram) {
                count = &call;
                OA_CHECK(call.arguments[2].offset == 1);
            } else {
                OA_CHECK(call.called == seal_calls_compress);
                OA_CHECK(call.arguments[2].offset == sample.state_length);
            }
        }
        const auto result = net_send_condenser_frame(
            condenser,
            wire,
            stats,
            sample.sender,
            sample.game_stored,
            sample.guaranteed != 0,
            sample.loss_enabled != 0,
            static_cast<int32_t>(sample.loss_percent)
        );
        OA_CHECK(result == sample.result);
        // Only recorded loss calls advance the independent stream.
        OA_CHECK(oa::base::rand15::rand15() == oa::base::rand15::rand15_step(&expected_seed));
        FrameImage image{};
        image.pending = sample.state_pending;
        image.staged_size = sample.state_length;
        apply_changes(image, seal_state, seal_changes, sample);
        OA_CHECK(condenser.staged_length == image.staged_size);
        std::array<uint8_t, 16> expected{};
        apply_changes(expected, seal_frame, seal_changes, sample);
        OA_CHECK(std::equal(expected.begin(), expected.end(), condenser.frame));
        OA_CHECK(sent.calls == (send ? 1 : 0));
        if (send) {
            OA_CHECK(sent.from == send->arguments[1].offset);
            OA_CHECK(sent.to == send->arguments[2].offset);
            OA_CHECK(sent.size == send->arguments[4].offset);
            OA_CHECK(sent.flags == sample.guaranteed);
            OA_CHECK(sent.bytes == expected);
        }
        OA_CHECK(stats.sent_datagrams == (count ? 1u : 0u));
        OA_CHECK(stats.sent_bytes == (count ? count->arguments[0].offset : 0));
        OA_CHECK(stats.condensed_bytes == (count ? count->arguments[1].offset : 0));
    }
}

/// Owns one shared session and counts how often its receive queue is polled.
struct Connection {
    std::unique_ptr<net::dplay::Engine> engine = std::make_unique<net::dplay::Engine>();
    net::session::Session session{};
    unsigned polls{};

    Connection() {
        session.initialized = true;
        session.backend.engine = engine.get();
        session.backend.context = this;
        session.backend.pump = [](void* context, uint32_t) {
            ++static_cast<Connection*>(context)->polls;
        };
    }

    /// Places a single message on the direct receive queue.
    void queue(uint32_t sender, const uint8_t* bytes, uint32_t size) {
        engine->queue_count = 1;
        engine->queue[0] = {sender, 19, 0, size};
        std::copy_n(bytes, size, engine->queue_bytes);
    }
};

/// Checks stored, compressed, damaged, raw and held messages, including unused destination bytes.
void check_receive() {
    for (const auto& sample : unpack_cases) {
        Connection connection;
        net::Condenser condenser{};
        net::TrafficStats stats{};
        std::array<uint8_t, 16> packet{};
        std::copy_n(sample.packet_wire, 10, packet.begin());
        std::array<uint8_t, 13> decoded{};
        if (sample.state_pending) {
            decoded = {16, 32, 48, 64};
            std::copy(decoded.begin(), decoded.end(), condenser.decoded);
            condenser.decoded_length = sample.state_length;
            condenser.retry_pending = true;
        }
        FrameImage image{};
        image.held = sample.state_pending;
        image.decoded_size = sample.state_length;
        auto expected = packet;
        uint32_t expected_size = sample.size_capacity;
        apply_changes(image, unpack_state, unpack_changes, sample);
        apply_changes(expected, unpack_packet, unpack_changes, sample);
        apply_changes(decoded, unpack_decoded, unpack_changes, sample);
        apply_changes(expected_size, unpack_size, unpack_changes, sample);
        unsigned polls = 0;
        uint32_t datagrams = 0;
        uint32_t wire_size = 0;
        for (const auto& call :
             std::span{unpack_calls}.subspan(sample.first_call, sample.call_count)) {
            if (call.called == unpack_calls_receive)
                ++polls;
            if (call.called == unpack_calls_datagram) {
                ++datagrams;
                wire_size = static_cast<uint32_t>(call.arguments[0].offset);
            }
        }
        if (polls)
            connection.queue(sample.session_sender, sample.packet_wire, sample.input_length);
        uint32_t size = sample.size_capacity;
        const auto result =
            net_decode_condenser_frame(condenser, connection.session, stats, packet.data(), size);
        if (datagrams && !sample.input_length && sample.result == 0) {
            OA_CHECK(result == 0x887700beu);
        } else {
            OA_CHECK(result == sample.result);
        }
        OA_CHECK(size == expected_size);
        OA_CHECK(connection.polls == polls);
        OA_CHECK(connection.session.recv_from == (polls ? sample.session_sender : 0));
        OA_CHECK(connection.session.recv_to == (polls ? 19u : 0u));
        OA_CHECK(stats.received_datagrams == datagrams);
        OA_CHECK(stats.received_bytes == wire_size);
        OA_CHECK(packet == expected);
        OA_CHECK(condenser.retry_pending == (image.held != 0));
        OA_CHECK(condenser.decoded_length == image.decoded_size);
        OA_CHECK(std::equal(decoded.begin(), decoded.end(), condenser.decoded));
    }
}

/// Supplies the record receiver's statuses in order and observes its retry capacity.
struct Frames {
    std::span<const PumpCall> calls{};
    const uint8_t* body{};
    uint32_t length{}, capacity{};
    unsigned polls{};
};

/// Answers a frame read, keeping the record until the caller has room.
uint32_t take_frame(void* context, uint32_t* from, uint32_t* to, uint8_t* bytes, uint32_t* size) {
    auto& frames = *static_cast<Frames*>(context);
    OA_CHECK(*size == frames.capacity);
    ++frames.polls;
    if (frames.calls.empty()) {
        OA_CHECK(false);
        return 0x887700be;
    }
    const auto& call = frames.calls.front();
    frames.calls = frames.calls.subspan(1);
    OA_CHECK(call.called == pump_calls_framed);
    const auto result = static_cast<uint32_t>(call.result.offset);
    if (result == 0x8877001e && !frames.calls.empty()) {
        OA_CHECK(frames.calls.front().called == pump_calls_grow);
        frames.capacity = static_cast<uint32_t>(frames.calls.front().arguments[2].offset);
        OA_CHECK(frames.capacity == frames.length);
        *size = frames.length;
        frames.calls = frames.calls.subspan(1);
    } else if (!result) {
        *from = 7;
        *to = 19;
        OA_CHECK(*size >= frames.length);
        if (*size >= frames.length)
            std::copy_n(frames.body, frames.length, bytes);
        *size = frames.length;
    }
    return result;
}

/// Checks the match switch, one retry through either receiver, and which traffic is counted.
void check_pump() {
    static_assert(std::size(pump_cases) == std::size(totals_cases));
    for (size_t i = 0; i < std::size(pump_cases); ++i) {
        const auto& sample = pump_cases[i];
        const auto& totals = totals_cases[i];
        OA_CHECK(sample.game_capacity == totals.game_capacity);
        OA_CHECK(sample.game_enabled == totals.game_enabled);
        OA_CHECK(sample.framed == totals.framed);
        OA_CHECK(sample.input_length == totals.input_length);
        OA_CHECK(std::ranges::equal(sample.packet_body, totals.packet_body));
        Connection connection;
        auto game = std::make_unique<KingdomsGame>();
        game->send_enable = sample.game_enabled;
        game->receive_capacity = sample.game_capacity;
        game->packet_buffer = 1;
        net::TrafficStats stats{};
        std::array<uint8_t, 4> packet{};
        const auto calls = std::span{pump_calls}.subspan(sample.first_call, sample.call_count);
        Frames frames{calls, sample.packet_body, sample.input_length, sample.game_capacity};
        auto reads = std::span{totals_calls}.subspan(totals.first_call, totals.call_count);
        const net::NetTransport receiver{&frames, nullptr, take_frame};
        unsigned direct = 0, framed = 0, records = 0, datagrams = 0;
        uint32_t bytes = 0, wire_bytes = 0;
        for (const auto& call : calls) {
            if (call.called != pump_calls_record && call.called != pump_calls_datagram) {
                OA_CHECK(!reads.empty());
                if (reads.empty())
                    return;
                const auto& read = reads.front();
                OA_CHECK(static_cast<unsigned>(call.called) == static_cast<unsigned>(read.called));
                OA_CHECK(call.result.offset == read.result.offset);
                reads = reads.subspan(1);
            }
            if (call.called == pump_calls_direct) {
                if (call.result.offset == 0)
                    connection.queue(7, sample.packet_body, sample.input_length);
                ++direct;
            } else if (call.called == pump_calls_framed) {
                ++framed;
            } else if (call.called == pump_calls_record) {
                ++records;
                OA_CHECK(call.arguments[0].offset == sample.packet_body[0]);
                bytes = static_cast<uint32_t>(call.arguments[1].offset);
            } else if (call.called == pump_calls_datagram) {
                ++datagrams;
                wire_bytes = static_cast<uint32_t>(call.arguments[0].offset);
            }
        }
        OA_CHECK(reads.empty());
        if (!sample.input_length)
            std::ranges::copy(sample.packet_body, packet.begin());
        auto expected = std::make_unique<KingdomsGame>(*game);
        apply_changes(*expected, pump_game, pump_changes, sample);
        auto counted = std::make_unique<KingdomsGame>(*game);
        apply_changes(*counted, totals_game, totals_changes, totals);
        const auto result = net_note_repeated_packet(
            *game, connection.session, stats, packet, sample.framed ? &receiver : nullptr
        );
        OA_CHECK(result == (sample.result != 0));
        OA_CHECK(std::memcmp(game.get(), expected.get(), sizeof(KingdomsGame)) == 0);
        OA_CHECK(result == (totals.result != 0));
        OA_CHECK(std::memcmp(game.get(), counted.get(), sizeof(KingdomsGame)) == 0);
        OA_CHECK(connection.polls == direct);
        OA_CHECK(frames.polls == framed);
        OA_CHECK(stats.channel_records[0] == records);
        OA_CHECK(stats.channel_bytes[0] == bytes);
        OA_CHECK(stats.received_datagrams == datagrams);
        OA_CHECK(stats.received_bytes == wire_bytes);
        OA_CHECK(stats.condensed_bytes == 0);
        OA_CHECK(stats.channel_records[0] == totals.records_after);
        OA_CHECK(stats.channel_bytes[0] == totals.bytes_after);
        OA_CHECK(stats.received_datagrams == totals.datagrams_after);
        OA_CHECK(stats.received_bytes == totals.wire_after);
        std::array<uint32_t, net::traffic_record_slots> counts{}, lengths{};
        counts[2] = totals.first_type_count_after;
        counts[20] = totals.single_byte_type_count_after;
        counts[45] = totals.previous_type_count_after;
        counts[46] = totals.last_type_count_after;
        lengths[2] = totals.first_type_bytes_after;
        lengths[20] = totals.single_byte_type_bytes_after;
        lengths[45] = totals.previous_type_bytes_after;
        lengths[46] = totals.last_type_bytes_after;
        for (size_t type = 0; type < counts.size(); ++type) {
            OA_CHECK(stats.record_count[type][0] == counts[type]);
            OA_CHECK(stats.record_bytes[type][0] == lengths[type]);
        }
        if (result) {
            OA_CHECK(connection.session.recv_from == 7);
            OA_CHECK(connection.session.recv_to == 19);
            OA_CHECK(
                std::equal(packet.begin(), packet.begin() + sample.input_length, sample.packet_body)
            );
        }
    }
}

/// Refuses invalid sizes from the network without overrunning the owner's storage or looping.
void check_capacity() {
    Connection connection;
    auto game = std::make_unique<KingdomsGame>();
    game->send_enable = 1;
    game->receive_capacity = 4;
    net::TrafficStats stats{};
    std::array<uint8_t, 4> storage{};
    const auto packet = std::span{storage}.first(3);
    OA_CHECK(!net_note_repeated_packet(*game, connection.session, stats, packet, nullptr));
    OA_CHECK(connection.polls == 0);
    game->receive_capacity = 1;
    const uint8_t body[] = {2, 4, 6, 8};
    connection.queue(7, body, 4);
    OA_CHECK(!net_note_repeated_packet(*game, connection.session, stats, packet, nullptr));
    OA_CHECK(connection.polls == 1);
    OA_CHECK(game->receive_capacity == 1);
    OA_CHECK(connection.engine->queue_count == 1);
    OA_CHECK(storage.back() == 0);
    OA_CHECK(stats.received_datagrams == 0);
    game->receive_capacity = 0;
    connection.queue(7, body, 0);
    OA_CHECK(!net_note_repeated_packet(*game, connection.session, stats, {}, nullptr));
    game->receive_capacity = 1;
    OA_CHECK(stats.channel_records[0] == 0);

    // A receiver that asks again for the same capacity cannot make progress.
    unsigned attempts = 0;
    net::NetTransport frames{
        &attempts, nullptr, [](void* context, uint32_t*, uint32_t*, uint8_t*, uint32_t*) {
            auto& reads = *static_cast<unsigned*>(context);
            return ++reads == 1 ? 0x8877001eu : 0x887700beu;
        }
    };
    OA_CHECK(!net_note_repeated_packet(*game, connection.session, stats, packet, &frames));
    OA_CHECK(attempts == 1);
    frames.receive = [](void*, uint32_t*, uint32_t*, uint8_t*, uint32_t* size) {
        *size = 2;
        return 0u;
    };
    OA_CHECK(!net_note_repeated_packet(*game, connection.session, stats, packet, &frames));
    OA_CHECK(stats.channel_records[0] == 0);
}
} // namespace

int main() {
    for (const auto& sample : join_size_cases)
        OA_CHECK(net_player_data_size() == sample.result);
    const auto pending = not_implemented_condenser();
    OA_CHECK(pending.size() == 2);
    if (pending.size() == 2) {
        OA_CHECK(pending[0].starts_with("net_grow_datagram_buffer"));
        OA_CHECK(pending[1].starts_with("net_decode_condenser_frame"));
    }
    check_staging();
    check_send();
    check_receive();
    check_pump();
    check_capacity();
    return oa::test::check_exit_status();
}
