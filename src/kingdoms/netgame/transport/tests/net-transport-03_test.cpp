// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Frame sends, sender selection and delivery from the Kingdoms record ring.

#include "oa/kingdoms/netgame/transport/receive.hpp"

#include "oa/base/rand15.hpp"
#include "oa/kingdoms/core/net.h"
#include "oa/netgame/transport/session.hpp"
#include "oa/test/check.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstring>
#include <memory>

namespace {
namespace net = oa::netgame;
namespace random_stream = oa::base::rand15;
using namespace oa::kingdoms;
using namespace oa::kingdoms::netgame::transport;

// Reference cases, generated: set txrrpspnjh, 3 cases. Do not edit by hand.
struct JoinWordCase {
    uint32_t base{};
    uint32_t result{};
};

inline constexpr JoinWordCase join_word_cases[] = {
    {0u, 17u},
    {4660u, 4677u},
    {4294967288u, 9u},
};
// End of reference cases txrrpspnjh.

// Reference cases, generated: set tjmsnvyzww, 7 cases. Do not edit by hand.
enum SendBodyBuffer : int8_t {
    send_body_game,
    send_body_payload,
    send_body_body,
    send_body_frame,
    send_body_options,
    send_body_loss
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SendBodyRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SendBodyCase {
    uint32_t sender{};
    uint32_t target{};
    SendBodyRef p_payload{};
    uint32_t length{};
    uint32_t game_stored{};
    SendBodyRef options_loss{};
    uint8_t loss_enabled{};
    uint32_t loss_percent{};
    SendBodyRef match{};
    SendBodyRef settings{};
    uint32_t guaranteed{};
    uint32_t remembered{};
    SendBodyRef staged{};
    SendBodyRef wire{};
    uint8_t pending{};
    uint32_t size{};
    uint8_t result{};
    bool remembered_written{};
    uint32_t remembered_after{};
    bool pending_written{};
    uint8_t pending_after{};
    bool size_written{};
    uint32_t size_after{};
    /// Index into send_body_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into send_body_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr SendBodyCase send_body_cases[] = {
    {41u,
     17u,
     {send_body_payload, 0},
     7u,
     0u,
     {send_body_loss, 0},
     1u,
     0u,
     {send_body_game, 0},
     {send_body_options, 0},
     0u,
     123u,
     {send_body_body, 0},
     {send_body_frame, 0},
     0u,
     0u,
     1u,
     true,
     17u,
     false,
     0,
     false,
     0,
     0,
     17,
     0,
     2},
    {11u,
     0u,
     {send_body_payload, 0},
     12u,
     0u,
     {send_body_loss, 0},
     1u,
     0u,
     {send_body_game, 0},
     {send_body_options, 0},
     0u,
     123u,
     {send_body_body, 0},
     {send_body_frame, 0},
     0u,
     0u,
     0u,
     true,
     0u,
     false,
     0,
     false,
     0,
     17,
     27,
     2,
     1},
    {33u,
     71u,
     {send_body_payload, 0},
     3u,
     0u,
     {send_body_loss, 0},
     1u,
     100u,
     {send_body_game, 0},
     {send_body_options, 0},
     1u,
     123u,
     {send_body_body, 0},
     {send_body_frame, 0},
     0u,
     0u,
     1u,
     true,
     71u,
     false,
     0,
     false,
     0,
     44,
     7,
     3,
     2},
    {23u,
     99u,
     {send_body_payload, 0},
     0u,
     0u,
     {send_body_loss, 0},
     1u,
     0u,
     {send_body_game, 0},
     {send_body_options, 0},
     0u,
     123u,
     {send_body_body, 0},
     {send_body_frame, 0},
     0u,
     0u,
     1u,
     true,
     99u,
     false,
     0,
     false,
     0,
     51,
     1,
     5,
     2},
    {33u,
     31u,
     {send_body_payload, 0},
     9u,
     0u,
     {send_body_loss, 0},
     1u,
     100u,
     {send_body_game, 0},
     {send_body_options, 0},
     0u,
     123u,
     {send_body_body, 0},
     {send_body_frame, 0},
     0u,
     0u,
     1u,
     true,
     31u,
     false,
     0,
     false,
     0,
     52,
     21,
     7,
     2},
    {41u,
     17u,
     {send_body_payload, 0},
     13u,
     0u,
     {send_body_loss, 0},
     1u,
     0u,
     {send_body_game, 0},
     {send_body_options, 0},
     0u,
     123u,
     {send_body_body, 0},
     {send_body_frame, 0},
     0u,
     0u,
     1u,
     true,
     17u,
     false,
     0,
     false,
     0,
     73,
     19,
     9,
     3},
    {41u,
     17u,
     {send_body_payload, 0},
     13u,
     1u,
     {send_body_loss, 0},
     0u,
     100u,
     {send_body_game, 0},
     {send_body_options, 0},
     0u,
     123u,
     {send_body_body, 0},
     {send_body_frame, 0},
     0u,
     0u,
     1u,
     true,
     17u,
     false,
     0,
     false,
     0,
     92,
     29,
     12,
     3},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SendBodyChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr SendBodyChange send_body_changes[] = {
    {send_body_body, 0, 0x61},   {send_body_body, 1, 0x61},   {send_body_body, 2, 0x61},
    {send_body_body, 3, 0x61},   {send_body_body, 4, 0x61},   {send_body_body, 5, 0x61},
    {send_body_body, 6, 0x61},   {send_body_frame, 0, 0x03},  {send_body_frame, 1, 0x92},
    {send_body_frame, 2, 0x01},  {send_body_frame, 3, 0x62},  {send_body_frame, 4, 0x65},
    {send_body_frame, 5, 0x64},  {send_body_frame, 6, 0x67},  {send_body_frame, 7, 0x61},
    {send_body_frame, 8, 0x61},  {send_body_frame, 9, 0x61},  {send_body_body, 0, 0x61},
    {send_body_body, 1, 0x61},   {send_body_body, 2, 0x61},   {send_body_body, 3, 0x61},
    {send_body_body, 4, 0x61},   {send_body_body, 5, 0x61},   {send_body_body, 6, 0x61},
    {send_body_body, 7, 0x61},   {send_body_body, 8, 0x61},   {send_body_body, 9, 0x61},
    {send_body_body, 10, 0x61},  {send_body_body, 11, 0x61},  {send_body_frame, 0, 0x03},
    {send_body_frame, 1, 0x9e},  {send_body_frame, 2, 0x03},  {send_body_frame, 3, 0x62},
    {send_body_frame, 4, 0x65},  {send_body_frame, 5, 0x64},  {send_body_frame, 6, 0x67},
    {send_body_frame, 7, 0x66},  {send_body_frame, 8, 0x69},  {send_body_frame, 9, 0x68},
    {send_body_frame, 10, 0x6b}, {send_body_frame, 11, 0x6a}, {send_body_frame, 12, 0x61},
    {send_body_frame, 13, 0x61}, {send_body_frame, 14, 0x61}, {send_body_body, 0, 0x61},
    {send_body_body, 1, 0x61},   {send_body_body, 2, 0x61},   {send_body_frame, 0, 0x03},
    {send_body_frame, 3, 0x61},  {send_body_frame, 4, 0x61},  {send_body_frame, 5, 0x61},
    {send_body_frame, 0, 0x03},  {send_body_body, 0, 0x61},   {send_body_body, 1, 0x61},
    {send_body_body, 2, 0x61},   {send_body_body, 3, 0x61},   {send_body_body, 4, 0x61},
    {send_body_body, 5, 0x61},   {send_body_body, 6, 0x61},   {send_body_body, 7, 0x61},
    {send_body_body, 8, 0x61},   {send_body_frame, 0, 0x03},  {send_body_frame, 1, 0x61},
    {send_body_frame, 2, 0x02},  {send_body_frame, 3, 0x62},  {send_body_frame, 4, 0x65},
    {send_body_frame, 5, 0x64},  {send_body_frame, 6, 0x67},  {send_body_frame, 7, 0x66},
    {send_body_frame, 8, 0x69},  {send_body_frame, 9, 0x61},  {send_body_frame, 10, 0x61},
    {send_body_frame, 11, 0x61}, {send_body_body, 0, 0x61},   {send_body_body, 1, 0x61},
    {send_body_body, 2, 0x61},   {send_body_body, 3, 0x61},   {send_body_body, 4, 0x61},
    {send_body_body, 5, 0x61},   {send_body_body, 6, 0x61},   {send_body_body, 7, 0x61},
    {send_body_body, 8, 0x61},   {send_body_body, 9, 0x61},   {send_body_body, 10, 0x61},
    {send_body_body, 11, 0x61},  {send_body_body, 12, 0x61},  {send_body_frame, 0, 0x04},
    {send_body_frame, 1, 0x8f},  {send_body_frame, 3, 0x05},  {send_body_frame, 4, 0x65},
    {send_body_frame, 5, 0x1f},  {send_body_frame, 6, 0x06},  {send_body_body, 0, 0x61},
    {send_body_body, 1, 0x61},   {send_body_body, 2, 0x61},   {send_body_body, 3, 0x61},
    {send_body_body, 4, 0x61},   {send_body_body, 5, 0x61},   {send_body_body, 6, 0x61},
    {send_body_body, 7, 0x61},   {send_body_body, 8, 0x61},   {send_body_body, 9, 0x61},
    {send_body_body, 10, 0x61},  {send_body_body, 11, 0x61},  {send_body_body, 12, 0x61},
    {send_body_frame, 0, 0x03},  {send_body_frame, 1, 0x0b},  {send_body_frame, 2, 0x04},
    {send_body_frame, 3, 0x62},  {send_body_frame, 4, 0x65},  {send_body_frame, 5, 0x64},
    {send_body_frame, 6, 0x67},  {send_body_frame, 7, 0x66},  {send_body_frame, 8, 0x69},
    {send_body_frame, 9, 0x68},  {send_body_frame, 10, 0x6b}, {send_body_frame, 11, 0x6a},
    {send_body_frame, 12, 0x6d}, {send_body_frame, 13, 0x61}, {send_body_frame, 14, 0x61},
    {send_body_frame, 15, 0x61},
};

enum SendBodyCalled : uint8_t {
    send_body_calls_compress,
    send_body_calls_send,
    send_body_calls_count,
    send_body_calls_roll
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SendBodyCall {
    SendBodyCalled called{};
    uint8_t argument_count{};
    SendBodyRef arguments[5]{};
    SendBodyRef result{};
};

inline constexpr SendBodyCall send_body_calls[] = {
    {send_body_calls_send,
     5,
     {{send_body_game, 95848}, {-1, 41}, {-1, 17}, {send_body_frame, 0}, {-1, 10}},
     {-1, 0}},
    {send_body_calls_count, 3, {{-1, 10}, {-1, 10}, {-1, 1}}, {-1, 0}},
    {send_body_calls_send,
     5,
     {{send_body_game, 95848}, {-1, 11}, {-1, 0}, {send_body_frame, 0}, {-1, 15}},
     {-1, 2289500350}},
    {send_body_calls_send,
     5,
     {{send_body_game, 95848}, {-1, 33}, {-1, 71}, {send_body_frame, 0}, {-1, 6}},
     {-1, 0}},
    {send_body_calls_count, 3, {{-1, 6}, {-1, 6}, {-1, 1}}, {-1, 0}},
    {send_body_calls_send,
     5,
     {{send_body_game, 95848}, {-1, 23}, {-1, 99}, {send_body_frame, 0}, {-1, 3}},
     {-1, 0}},
    {send_body_calls_count, 3, {{-1, 3}, {-1, 3}, {-1, 1}}, {-1, 0}},
    {send_body_calls_roll, 0, {}, {-1, 17461}},
    {send_body_calls_count, 3, {{-1, 12}, {-1, 12}, {-1, 1}}, {-1, 0}},
    {send_body_calls_compress, 3, {{send_body_frame, 3}, {send_body_body, 0}, {-1, 13}}, {-1, 7}},
    {send_body_calls_send,
     5,
     {{send_body_game, 95848}, {-1, 41}, {-1, 17}, {send_body_frame, 0}, {-1, 10}},
     {-1, 0}},
    {send_body_calls_count, 3, {{-1, 16}, {-1, 10}, {-1, 1}}, {-1, 0}},
    {send_body_calls_compress, 3, {{send_body_frame, 3}, {send_body_body, 0}, {-1, 13}}, {-1, 7}},
    {send_body_calls_send,
     5,
     {{send_body_game, 95848}, {-1, 41}, {-1, 17}, {send_body_frame, 0}, {-1, 16}},
     {-1, 0}},
    {send_body_calls_count, 3, {{-1, 16}, {-1, 16}, {-1, 1}}, {-1, 0}},
};
// End of reference cases tjmsnvyzww.

// Reference cases, generated: set vmjpvhynpk, 5 cases. Do not edit by hand.
enum FindPeerBuffer : int8_t { find_peer_receiver, find_peer_game };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct FindPeerRef {
    int8_t buffer{};
    int64_t offset{};
};

struct FindPeerCase {
    FindPeerRef p_receiver{};
    uint32_t peer{};
    int32_t receiver_slot0{};
    int32_t receiver_slot1{};
    int32_t receiver_slot2{};
    int32_t receiver_slot3{};
    int32_t receiver_slot4{};
    int32_t receiver_slot5{};
    int32_t receiver_slot6{};
    int32_t receiver_slot7{};
    int32_t receiver_slot8{};
    int32_t receiver_slot9{};
    uint32_t game_seat0{};
    uint32_t game_seat1{};
    uint32_t game_seat2{};
    uint32_t game_seat3{};
    uint32_t game_seat4{};
    uint32_t game_seat5{};
    uint32_t game_seat6{};
    uint32_t game_seat7{};
    uint32_t game_seat8{};
    uint32_t game_seat9{};
    FindPeerRef match{};
    FindPeerRef result{};
    /// Index into find_peer_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr FindPeerCase find_peer_cases[] = {
    {{find_peer_receiver, 0},
     70u,
     61,
     62,
     63,
     64,
     65,
     66,
     67,
     68,
     69,
     70,
     61u,
     62u,
     63u,
     64u,
     65u,
     66u,
     67u,
     68u,
     69u,
     70u,
     {find_peer_game, 0},
     {find_peer_receiver, 500},
     0,
     0},
    {{find_peer_receiver, 0},
     89u,
     61,
     62,
     63,
     64,
     65,
     66,
     67,
     68,
     69,
     -1,
     61u,
     62u,
     63u,
     64u,
     65u,
     66u,
     67u,
     68u,
     69u,
     70u,
     {find_peer_game, 0},
     {find_peer_receiver, 500},
     0,
     1},
    {{find_peer_receiver, 0},
     70u,
     61,
     -1,
     63,
     64,
     65,
     66,
     67,
     68,
     69,
     70,
     61u,
     62u,
     63u,
     64u,
     65u,
     66u,
     67u,
     68u,
     69u,
     70u,
     {find_peer_game, 0},
     {find_peer_receiver, 84},
     1,
     1},
    {{find_peer_receiver, 0},
     93u,
     61,
     62,
     63,
     64,
     65,
     66,
     67,
     68,
     69,
     70,
     61u,
     62u,
     63u,
     64u,
     65u,
     66u,
     67u,
     68u,
     69u,
     87u,
     {find_peer_game, 0},
     {find_peer_receiver, 500},
     2,
     1},
    {{find_peer_receiver, 0},
     93u,
     61,
     62,
     63,
     64,
     65,
     66,
     67,
     68,
     69,
     70,
     61u,
     62u,
     63u,
     64u,
     65u,
     66u,
     67u,
     68u,
     69u,
     70u,
     {find_peer_game, 0},
     {-1, 0},
     3,
     0},
};

enum FindPeerCalled : uint8_t { find_peer_calls_bind };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct FindPeerCall {
    FindPeerCalled called{};
    uint8_t argument_count{};
    FindPeerRef arguments[2]{};
    FindPeerRef result{};
};

inline constexpr FindPeerCall find_peer_calls[] = {
    {find_peer_calls_bind, 2, {{find_peer_receiver, 500}, {-1, 89}}, {-1, 0}},
    {find_peer_calls_bind, 2, {{find_peer_receiver, 84}, {-1, 70}}, {-1, 0}},
    {find_peer_calls_bind, 2, {{find_peer_receiver, 500}, {-1, 93}}, {-1, 0}},
};
// End of reference cases vmjpvhynpk.

// Reference cases, generated: set rtkmghywrg, 7 cases. Do not edit by hand.
enum SplitFrameBuffer : int8_t {
    split_frame_queue,
    split_frame_frame,
    split_frame_copy,
    split_frame_ring
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SplitFrameRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SplitFrameCase {
    SplitFrameRef p_queue{};
    SplitFrameRef p_frame{};
    uint32_t length{};
    int32_t tick{};
    uint32_t source{};
    uint32_t destination{};
    uint32_t fresh{};
    int32_t queue_previous{};
    uint32_t queue_capacity{};
    uint32_t queue_retries{};
    SplitFrameRef queue_copy{};
    SplitFrameRef queue_ring{};
    uint32_t queue_sender{};
    uint32_t queue_target{};
    uint8_t frame_data[20]{};
    uint32_t ring_used{};
    uint32_t ring_read{};
    int32_t ring_write{};
    uint32_t ring_last_tick{};
    SplitFrameRef ring_last_data{};
    uint32_t ring_last_length{};
    uint32_t short_record{};
    uint32_t first_record{};
    uint32_t small_record{};
    uint32_t result{};
    /// Index into split_frame_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr SplitFrameCase split_frame_cases[] = {
    {{split_frame_queue, 0},
     {split_frame_frame, 0},
     20u,
     102,
     74u,
     62u,
     1u,
     100,
     20u,
     2u,
     {split_frame_copy, 0},
     {split_frame_ring, 0},
     77u,
     43u,
     {254u, 255u, 255u, 255u, 20u, 44u,  3u,   0u, 45u,  4u,
      0u,   187u, 46u,  5u,   0u,  171u, 205u, 3u, 170u, 187u},
     0u,
     0u,
     -1,
     0u,
     {-1, 0},
     0u,
     1u,
     9u,
     3u,
     1u,
     0,
     41},
    {{split_frame_queue, 0},
     {split_frame_frame, 0},
     20u,
     200,
     74u,
     62u,
     0u,
     100,
     20u,
     2u,
     {split_frame_copy, 0},
     {split_frame_ring, 0},
     77u,
     43u,
     {254u, 255u, 255u, 255u, 20u, 44u,  3u,   0u, 45u,  4u,
      0u,   187u, 46u,  5u,   0u,  171u, 205u, 3u, 170u, 187u},
     0u,
     0u,
     -1,
     0u,
     {-1, 0},
     0u,
     1u,
     9u,
     3u,
     1u,
     41,
     41},
    {{split_frame_queue, 0},
     {split_frame_frame, 0},
     20u,
     17,
     74u,
     62u,
     1u,
     3,
     20u,
     2u,
     {split_frame_copy, 0},
     {split_frame_ring, 0},
     77u,
     43u,
     {254u, 255u, 255u, 255u, 20u, 44u,  3u,   0u, 45u,  4u,
      0u,   187u, 46u,  5u,   0u,  171u, 205u, 3u, 170u, 187u},
     1u,
     511u,
     511,
     18u,
     {split_frame_copy, 4},
     3u,
     1u,
     9u,
     3u,
     0u,
     82,
     8},
    {{split_frame_queue, 0},
     {split_frame_frame, 0},
     11u,
     2147483647,
     74u,
     62u,
     1u,
     2147483644,
     20u,
     2u,
     {split_frame_copy, 0},
     {split_frame_ring, 0},
     77u,
     43u,
     {254u, 255u, 255u, 255u, 20u, 44u, 3u, 0u, 45u, 4u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0u,
     0u,
     -1,
     0u,
     {-1, 0},
     0u,
     1u,
     9u,
     3u,
     1u,
     90,
     27},
    {{split_frame_queue, 0},
     {split_frame_frame, 0},
     0u,
     18,
     74u,
     62u,
     1u,
     10,
     20u,
     2u,
     {split_frame_copy, 0},
     {split_frame_ring, 0},
     77u,
     43u,
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0u,
     0u,
     -1,
     0u,
     {-1, 0},
     0u,
     1u,
     9u,
     3u,
     1u,
     117,
     1},
    {{split_frame_queue, 0},
     {split_frame_frame, 0},
     6u,
     12,
     74u,
     62u,
     1u,
     9,
     20u,
     2u,
     {split_frame_copy, 0},
     {split_frame_ring, 0},
     77u,
     43u,
     {254u, 255u, 255u, 255u, 1u, 20u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0u,
     0u,
     -1,
     0u,
     {-1, 0},
     0u,
     1u,
     9u,
     3u,
     1u,
     118,
     10},
    {{split_frame_queue, 0},
     {split_frame_frame, 0},
     15u,
     17,
     74u,
     62u,
     1u,
     9,
     20u,
     2u,
     {split_frame_copy, 0},
     {split_frame_ring, 0},
     77u,
     43u,
     {254u, 255u, 255u, 255u, 2u, 0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 47u, 20u, 0u, 0u, 0u, 0u, 0u},
     0u,
     0u,
     -1,
     0u,
     {-1, 0},
     0u,
     1u,
     9u,
     3u,
     1u,
     128,
     26},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SplitFrameChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr SplitFrameChange split_frame_changes[] = {
    {split_frame_queue, 0, 0x66},  {split_frame_queue, 8, 0x00},  {split_frame_queue, 20, 0x4a},
    {split_frame_queue, 24, 0x3e}, {split_frame_copy, 0, 0xfe},   {split_frame_copy, 1, 0xff},
    {split_frame_copy, 2, 0xff},   {split_frame_copy, 3, 0xff},   {split_frame_copy, 4, 0x14},
    {split_frame_copy, 5, 0x2c},   {split_frame_copy, 6, 0x03},   {split_frame_copy, 8, 0x2d},
    {split_frame_copy, 9, 0x04},   {split_frame_copy, 11, 0xbb},  {split_frame_copy, 12, 0x2e},
    {split_frame_copy, 13, 0x05},  {split_frame_copy, 15, 0xab},  {split_frame_copy, 16, 0xcd},
    {split_frame_copy, 17, 0x03},  {split_frame_copy, 18, 0xaa},  {split_frame_copy, 19, 0xbb},
    {split_frame_ring, 0, 0x05},   {split_frame_ring, 8, 0x04},   {split_frame_ring, 9, 0x00},
    {split_frame_ring, 10, 0x00},  {split_frame_ring, 11, 0x00},  {split_frame_ring, 12, 0x66},
    {split_frame_ring, 16, 0x04},  {split_frame_ring, 20, 0x01},  {split_frame_ring, 24, 0x67},
    {split_frame_ring, 28, 0x05},  {split_frame_ring, 32, 0x03},  {split_frame_ring, 36, 0x67},
    {split_frame_ring, 40, 0x08},  {split_frame_ring, 44, 0x04},  {split_frame_ring, 48, 0x68},
    {split_frame_ring, 52, 0x0c},  {split_frame_ring, 56, 0x05},  {split_frame_ring, 60, 0x68},
    {split_frame_ring, 64, 0x11},  {split_frame_ring, 68, 0x03},  {split_frame_queue, 0, 0xc8},
    {split_frame_queue, 8, 0x00},  {split_frame_queue, 20, 0x4a}, {split_frame_queue, 24, 0x3e},
    {split_frame_copy, 0, 0xfe},   {split_frame_copy, 1, 0xff},   {split_frame_copy, 2, 0xff},
    {split_frame_copy, 3, 0xff},   {split_frame_copy, 4, 0x14},   {split_frame_copy, 5, 0x2c},
    {split_frame_copy, 6, 0x03},   {split_frame_copy, 8, 0x2d},   {split_frame_copy, 9, 0x04},
    {split_frame_copy, 11, 0xbb},  {split_frame_copy, 12, 0x2e},  {split_frame_copy, 13, 0x05},
    {split_frame_copy, 15, 0xab},  {split_frame_copy, 16, 0xcd},  {split_frame_copy, 17, 0x03},
    {split_frame_copy, 18, 0xaa},  {split_frame_copy, 19, 0xbb},  {split_frame_ring, 0, 0x05},
    {split_frame_ring, 8, 0x04},   {split_frame_ring, 9, 0x00},   {split_frame_ring, 10, 0x00},
    {split_frame_ring, 11, 0x00},  {split_frame_ring, 12, 0xc8},  {split_frame_ring, 16, 0x04},
    {split_frame_ring, 20, 0x01},  {split_frame_ring, 24, 0xc8},  {split_frame_ring, 28, 0x05},
    {split_frame_ring, 32, 0x03},  {split_frame_ring, 36, 0xc8},  {split_frame_ring, 40, 0x08},
    {split_frame_ring, 44, 0x04},  {split_frame_ring, 48, 0xc8},  {split_frame_ring, 52, 0x0c},
    {split_frame_ring, 56, 0x05},  {split_frame_ring, 60, 0xc8},  {split_frame_ring, 64, 0x11},
    {split_frame_ring, 68, 0x03},  {split_frame_queue, 8, 0x03},  {split_frame_ring, 4, 0x00},
    {split_frame_ring, 5, 0x00},   {split_frame_ring, 8, 0x00},   {split_frame_ring, 9, 0x00},
    {split_frame_ring, 12, 0x11},  {split_frame_ring, 16, 0x04},  {split_frame_ring, 20, 0x03},
    {split_frame_queue, 0, 0xff},  {split_frame_queue, 8, 0x00},  {split_frame_queue, 20, 0x4a},
    {split_frame_queue, 24, 0x3e}, {split_frame_copy, 0, 0xfe},   {split_frame_copy, 1, 0xff},
    {split_frame_copy, 2, 0xff},   {split_frame_copy, 3, 0xff},   {split_frame_copy, 4, 0x14},
    {split_frame_copy, 5, 0x2c},   {split_frame_copy, 6, 0x03},   {split_frame_copy, 8, 0x2d},
    {split_frame_copy, 9, 0x04},   {split_frame_ring, 0, 0x02},   {split_frame_ring, 8, 0x01},
    {split_frame_ring, 9, 0x00},   {split_frame_ring, 10, 0x00},  {split_frame_ring, 11, 0x00},
    {split_frame_ring, 12, 0xff},  {split_frame_ring, 13, 0xff},  {split_frame_ring, 14, 0xff},
    {split_frame_ring, 15, 0x7f},  {split_frame_ring, 16, 0x04},  {split_frame_ring, 20, 0x01},
    {split_frame_ring, 27, 0x80},  {split_frame_ring, 28, 0x05},  {split_frame_ring, 32, 0x03},
    {split_frame_queue, 0, 0x12},  {split_frame_queue, 0, 0x0c},  {split_frame_queue, 8, 0x00},
    {split_frame_queue, 20, 0x4a}, {split_frame_queue, 24, 0x3e}, {split_frame_copy, 0, 0xfe},
    {split_frame_copy, 1, 0xff},   {split_frame_copy, 2, 0xff},   {split_frame_copy, 3, 0xff},
    {split_frame_copy, 4, 0x01},   {split_frame_copy, 5, 0x14},   {split_frame_queue, 0, 0x11},
    {split_frame_queue, 8, 0x00},  {split_frame_queue, 20, 0x4a}, {split_frame_queue, 24, 0x3e},
    {split_frame_copy, 0, 0xfe},   {split_frame_copy, 1, 0xff},   {split_frame_copy, 2, 0xff},
    {split_frame_copy, 3, 0xff},   {split_frame_copy, 4, 0x02},   {split_frame_copy, 6, 0x01},
    {split_frame_copy, 7, 0x02},   {split_frame_copy, 8, 0x03},   {split_frame_copy, 9, 0x04},
    {split_frame_copy, 10, 0x05},  {split_frame_copy, 11, 0x06},  {split_frame_copy, 12, 0x07},
    {split_frame_copy, 13, 0x2f},  {split_frame_copy, 14, 0x14},  {split_frame_ring, 0, 0x01},
    {split_frame_ring, 8, 0x00},   {split_frame_ring, 9, 0x00},   {split_frame_ring, 10, 0x00},
    {split_frame_ring, 11, 0x00},  {split_frame_ring, 12, 0x11},  {split_frame_ring, 16, 0x04},
    {split_frame_ring, 20, 0x09},
};
// End of reference cases rtkmghywrg.

// Reference cases, generated: set gksrwywyrq, 6 cases. Do not edit by hand.
enum DueRecordBuffer : int8_t {
    due_record_receiver,
    due_record_session,
    due_record_packet,
    due_record_size,
    due_record_ring,
    due_record_body,
    due_record_game
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DueRecordRef {
    int8_t buffer{};
    int64_t offset{};
};

struct DueRecordCase {
    DueRecordRef p_receiver{};
    DueRecordRef p_session{};
    DueRecordRef p_packet{};
    DueRecordRef p_size{};
    int32_t receiver_first{};
    DueRecordRef receiver_ring{};
    uint32_t receiver_from{};
    uint32_t receiver_to{};
    int32_t receiver_next{};
    DueRecordRef receiver_buffer{};
    uint32_t receiver_capacity{};
    uint32_t size_capacity{};
    uint32_t ring_count{};
    uint32_t ring_read{};
    uint32_t ring_write{};
    int32_t ring_stamp{};
    DueRecordRef ring_data{};
    uint32_t ring_length{};
    uint8_t body_data[8]{};
    DueRecordRef match{};
    uint32_t result{};
    /// Index into due_record_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into due_record_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr DueRecordCase due_record_cases[] = {
    {{due_record_receiver, 0},
     {due_record_session, 0},
     {due_record_packet, 0},
     {due_record_size, 0},
     19,
     {due_record_ring, 0},
     19u,
     27u,
     -1,
     {due_record_body, 0},
     8u,
     8u,
     1u,
     511u,
     511u,
     17,
     {due_record_body, 0},
     3u,
     {3u, 250u, 9u, 0u, 0u, 0u, 0u, 0u},
     {due_record_game, 0},
     0u,
     0,
     9,
     0,
     1},
    {{due_record_receiver, 0},
     {due_record_session, 0},
     {due_record_packet, 0},
     {due_record_size, 0},
     19,
     {due_record_ring, 0},
     19u,
     27u,
     -1,
     {due_record_body, 0},
     8u,
     8u,
     1u,
     511u,
     511u,
     18,
     {due_record_body, 0},
     3u,
     {3u, 250u, 9u, 0u, 0u, 0u, 0u, 0u},
     {due_record_game, 0},
     2289500350u,
     9,
     0,
     1,
     2},
    {{due_record_receiver, 0},
     {due_record_session, 0},
     {due_record_packet, 0},
     {due_record_size, 0},
     19,
     {due_record_ring, 0},
     19u,
     27u,
     -1,
     {due_record_body, 0},
     8u,
     8u,
     1u,
     511u,
     511u,
     47,
     {due_record_body, 0},
     3u,
     {3u, 250u, 9u, 0u, 0u, 0u, 0u, 0u},
     {due_record_game, 0},
     2289500350u,
     9,
     0,
     3,
     2},
    {{due_record_receiver, 0},
     {due_record_session, 0},
     {due_record_packet, 0},
     {due_record_size, 0},
     19,
     {due_record_ring, 0},
     19u,
     27u,
     -1,
     {due_record_body, 0},
     8u,
     8u,
     1u,
     511u,
     511u,
     48,
     {due_record_body, 0},
     3u,
     {3u, 250u, 9u, 0u, 0u, 0u, 0u, 0u},
     {due_record_game, 0},
     0u,
     9,
     9,
     5,
     1},
    {{due_record_receiver, 0},
     {due_record_session, 0},
     {due_record_packet, 0},
     {due_record_size, 0},
     19,
     {due_record_ring, 0},
     19u,
     27u,
     -1,
     {due_record_body, 0},
     8u,
     8u,
     1u,
     511u,
     511u,
     29,
     {due_record_body, 0},
     3u,
     {3u, 250u, 9u, 0u, 0u, 0u, 0u, 0u},
     {due_record_game, 0},
     0u,
     18,
     9,
     6,
     1},
    {{due_record_receiver, 0},
     {due_record_session, 0},
     {due_record_packet, 0},
     {due_record_size, 0},
     19,
     {due_record_ring, 0},
     19u,
     27u,
     -1,
     {due_record_body, 0},
     8u,
     8u,
     1u,
     511u,
     511u,
     (-2147483647 - 1),
     {due_record_body, 0},
     3u,
     {3u, 250u, 9u, 0u, 0u, 0u, 0u, 0u},
     {due_record_game, 0},
     2289500350u,
     27,
     0,
     7,
     2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct DueRecordChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr DueRecordChange due_record_changes[] = {
    {due_record_session, 1364, 0x13}, {due_record_session, 1368, 0x1b},
    {due_record_packet, 0, 0x03},     {due_record_packet, 1, 0xfa},
    {due_record_packet, 2, 0x09},     {due_record_size, 0, 0x03},
    {due_record_ring, 0, 0x00},       {due_record_ring, 4, 0x00},
    {due_record_ring, 5, 0x00},       {due_record_session, 1364, 0x13},
    {due_record_session, 1368, 0x1b}, {due_record_packet, 0, 0x03},
    {due_record_packet, 1, 0xfa},     {due_record_packet, 2, 0x09},
    {due_record_size, 0, 0x03},       {due_record_ring, 0, 0x00},
    {due_record_ring, 4, 0x00},       {due_record_ring, 5, 0x00},
    {due_record_session, 1364, 0x13}, {due_record_session, 1368, 0x1b},
    {due_record_packet, 0, 0x03},     {due_record_packet, 1, 0xfa},
    {due_record_packet, 2, 0x09},     {due_record_size, 0, 0x03},
    {due_record_ring, 0, 0x00},       {due_record_ring, 4, 0x00},
    {due_record_ring, 5, 0x00},
};

enum DueRecordCalled : uint8_t { due_record_calls_clock, due_record_calls_decode };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct DueRecordCall {
    DueRecordCalled called{};
    uint8_t argument_count{};
    DueRecordRef arguments[4]{};
    DueRecordRef result{};
};

inline constexpr DueRecordCall due_record_calls[] = {
    {due_record_calls_clock, 0, {}, {-1, 17}},
    {due_record_calls_clock, 0, {}, {-1, 17}},
    {due_record_calls_decode,
     4,
     {{-3, 0}, {due_record_game, 95848}, {due_record_body, 0}, {due_record_receiver, 556}},
     {-1, 2289500350}},
    {due_record_calls_clock, 0, {}, {-1, 17}},
    {due_record_calls_decode,
     4,
     {{-3, 0}, {due_record_game, 95848}, {due_record_body, 0}, {due_record_receiver, 556}},
     {-1, 2289500350}},
    {due_record_calls_clock, 0, {}, {-1, 17}},
    {due_record_calls_clock, 0, {}, {-1, 0}},
    {due_record_calls_clock, 0, {}, {-1, 2147483647}},
    {due_record_calls_decode,
     4,
     {{-3, 0}, {due_record_game, 95848}, {due_record_body, 0}, {due_record_receiver, 556}},
     {-1, 2289500350}},
};
// End of reference cases gksrwywyrq.

/// Builds the expected image of one buffer, preserving bytes the call left alone.
template <class T, class Change, std::size_t N, class Case>
void apply(T& object, int8_t buffer, const Change (&changes)[N], const Case& sample) {
    auto bytes = std::as_writable_bytes(std::span{&object, 1});
    for (const auto& change :
         std::span{changes}.subspan(sample.first_change, sample.change_count)) {
        if (change.buffer == buffer) {
            OA_CHECK(change.offset < bytes.size());
            if (change.offset < bytes.size())
                bytes[change.offset] = static_cast<std::byte>(change.value);
        }
    }
}

/// Checks the full version calculation and the low word a session publishes.
void check_join() {
    for (const auto& sample : join_word_cases) {
        const auto version = net_join_version_word(sample.base);
        OA_CHECK(version == sample.result);
        net::WireRules rules{};
        rules.join_version_word = static_cast<uint16_t>(version);
        net::session::Session session{};
        net::session::session_use_rules(&session, rules);
        OA_CHECK(session.join_version_word == static_cast<uint16_t>(sample.result));
    }
    OA_CHECK(net_join_version_word() == 17);
}

struct Send {
    const SendBodyCall* expected{};
    uint32_t flags{};
    std::array<uint8_t, 16> bytes{};
    unsigned calls{};
};

/// Checks the destination and bytes at the instant the session receives the frame.
uint32_t send(
    void* context, uint32_t from, uint32_t to, uint32_t flags, const uint8_t* data, uint32_t size
) {
    auto& capture = *static_cast<Send*>(context);
    ++capture.calls;
    OA_CHECK(capture.expected);
    if (!capture.expected)
        return 1;
    const auto& call = *capture.expected;
    OA_CHECK(from == call.arguments[1].offset);
    OA_CHECK(to == call.arguments[2].offset);
    OA_CHECK(flags == capture.flags);
    OA_CHECK(size == call.arguments[4].offset);
    OA_CHECK(size <= capture.bytes.size());
    if (size <= capture.bytes.size())
        OA_CHECK(std::equal(data, data + size, capture.bytes.begin()));
    return static_cast<uint32_t>(call.result.offset);
}

/// Checks broadcast, failure, compression, disabled loss, guaranteed delivery and simulated loss.
void check_send() {
    net::Condenser condenser{};
    std::array<uint8_t, 13> payload{};
    payload.fill(0x61);
    for (const auto& sample : send_body_cases) {
        condenser = {};
        condenser.target_id = sample.remembered;
        Send capture{};
        capture.flags = sample.guaranteed;
        apply(capture.bytes, send_body_frame, send_body_changes, sample);
        std::array<uint8_t, 13> staged{};
        apply(staged, send_body_body, send_body_changes, sample);
        const SendBodyCall* count = nullptr;
        uint32_t seed = 25404;
        random_stream::rand15_seed(seed);
        for (const auto& call :
             std::span{send_body_calls}.subspan(sample.first_call, sample.call_count)) {
            switch (call.called) {
            case send_body_calls_compress:
                OA_CHECK(call.arguments[2].offset == sample.length);
                break;
            case send_body_calls_roll:
                OA_CHECK(random_stream::rand15_step(&seed) == call.result.offset);
                break;
            case send_body_calls_send:
                capture.expected = &call;
                break;
            case send_body_calls_count:
                count = &call;
                break;
            }
        }
        net::TrafficStats stats{};
        const bool sent = net_log_send_size(
            condenser,
            {&capture, send, nullptr},
            stats,
            sample.sender,
            sample.target,
            std::span{payload}.first(sample.length),
            sample.game_stored,
            sample.guaranteed != 0,
            sample.loss_enabled != 0,
            static_cast<int32_t>(sample.loss_percent)
        );
        OA_CHECK(static_cast<uint8_t>(sent) == sample.result);
        OA_CHECK(capture.calls == (capture.expected ? 1u : 0u));
        OA_CHECK(random_stream::rand15() == random_stream::rand15_step(&seed));
        OA_CHECK(
            condenser.target_id ==
            (sample.remembered_written ? sample.remembered_after : sample.remembered)
        );
        OA_CHECK(
            condenser.staged_length == (sample.size_written ? sample.size_after : sample.size)
        );
        OA_CHECK(std::equal(staged.begin(), staged.end(), condenser.staged));
        OA_CHECK(std::equal(capture.bytes.begin(), capture.bytes.end(), condenser.frame));
        OA_CHECK(stats.sent_datagrams == (count ? count->arguments[2].offset : 0));
        OA_CHECK(stats.sent_bytes == (count ? count->arguments[0].offset : 0));
        OA_CHECK(stats.condensed_bytes == (count ? count->arguments[1].offset : 0));
    }

    // A rejected stage must not send the previous payload.
    std::array<uint8_t, 2798> oversized{};
    Send capture{};
    net::TrafficStats stats{};
    OA_CHECK(!net_log_send_size(
        condenser, {&capture, send, nullptr}, stats, 11, 73, oversized, 0, false, false, 0
    ));
    OA_CHECK(capture.calls == 0);
}

/// Checks the first hole, the last match, a reclaimed slot and a full table.
void check_peers() {
    auto game = std::make_unique<KingdomsGame>();
    auto receiver = std::make_unique<net::FrameReceiver>();
    for (const auto& sample : find_peer_cases) {
        const int32_t slots[] = {
            sample.receiver_slot0,
            sample.receiver_slot1,
            sample.receiver_slot2,
            sample.receiver_slot3,
            sample.receiver_slot4,
            sample.receiver_slot5,
            sample.receiver_slot6,
            sample.receiver_slot7,
            sample.receiver_slot8,
            sample.receiver_slot9
        };
        const uint32_t seats[] = {
            sample.game_seat0,
            sample.game_seat1,
            sample.game_seat2,
            sample.game_seat3,
            sample.game_seat4,
            sample.game_seat5,
            sample.game_seat6,
            sample.game_seat7,
            sample.game_seat8,
            sample.game_seat9
        };
        net::frame_receiver_init(receiver.get());
        for (std::size_t i = 0; i < 10; ++i) {
            auto& slot = receiver->peers[i];
            slot.peer_id = slots[i];
            slot.last_sequence = -19;
            slot.saved_length = 5;
            game->players[i].directplay_id = seats[i];
        }
        // The spare seat must not keep the last peer in play.
        game->players[10].directplay_id = 70;
        const auto* found = net_find_player_frame(*receiver, *game, sample.peer);
        OA_CHECK((found != nullptr) == (sample.result.buffer == find_peer_receiver));
        if (!found)
            continue;
        const auto index = static_cast<std::size_t>(found - receiver->peers);
        const auto position =
            offsetof(KingdomsFrameReceiver, players) + index * sizeof(KingdomsPlayerFrame);
        OA_CHECK(position == static_cast<std::size_t>(sample.result.offset));
        if (sample.call_count) {
            const auto& bind = find_peer_calls[sample.first_call];
            OA_CHECK(bind.arguments[0].offset == sample.result.offset);
            OA_CHECK(found->peer_id == bind.arguments[1].offset);
            OA_CHECK(found->saved_to_id == 0xffffffffu);
            OA_CHECK(found->last_sequence == -1);
            OA_CHECK(found->saved_length == 0);
        } else {
            OA_CHECK(found->peer_id == slots[index]);
            OA_CHECK(found->last_sequence == -19);
            OA_CHECK(found->saved_length == 5);
        }
    }
}

/// Checks the shared slot defaults and the first delivery when two frames compete.
void check_sequence() {
    auto receiver = std::make_unique<net::FrameReceiver>();
    auto& slot = receiver->peers[0];
    slot.peer_id = 19;
    slot.saved_to_id = 37;
    slot.last_sequence = -2;
    slot.saved_length = 5;
    slot.records.count = 3;
    slot.records.write_index = 4;
    slot.records.read_index = 2;
    net::frame_receiver_init(receiver.get());
    OA_CHECK(slot.peer_id == -1);
    OA_CHECK(slot.saved_to_id == 0xffffffffu);
    OA_CHECK(slot.last_sequence == -1);
    OA_CHECK(slot.saved_length == 0);
    OA_CHECK(slot.records.count == 0);
    OA_CHECK(slot.records.read_index == 0);
    OA_CHECK(slot.records.write_index == -1);

    constexpr uint8_t first[] = {0xfe, 0xff, 0xff, 0xff, 0x14};
    constexpr uint8_t direct[] = {0xff, 0xff, 0xff, 0xff, 0x14};
    constexpr uint8_t ahead[] = {0xfb, 0xff, 0xff, 0xff, 0x14};
    constexpr uint8_t missing[] = {0xfc, 0xff, 0xff, 0xff, 0x14};
    net::FrameDeliveries out{};
    OA_CHECK(
        net::frame_receiver_accept(receiver.get(), 19, 27, first, 5, &out) == net::WireError::ok
    );
    OA_CHECK(slot.last_sequence == -2);
    OA_CHECK(out.count == 1 && out.items[0].fresh && out.items[0].frame == first);
    OA_CHECK(
        net::frame_receiver_accept(receiver.get(), 19, 27, direct, 5, &out) == net::WireError::ok
    );
    OA_CHECK(slot.last_sequence == -2);
    OA_CHECK(out.count == 1 && out.items[0].fresh && out.items[0].frame == direct);
    OA_CHECK(
        net::frame_receiver_accept(receiver.get(), 19, 27, ahead, 5, &out) == net::WireError::ok
    );
    OA_CHECK(out.count == 0 && out.held);
    OA_CHECK(slot.saved_length == 5 && slot.saved_to_id == 27);
    OA_CHECK(std::ranges::equal(ahead, std::span{slot.saved_frame}.first(5)));
    OA_CHECK(
        net::frame_receiver_accept(receiver.get(), 19, 27, missing, 5, &out) == net::WireError::ok
    );
    OA_CHECK(out.count > 0 && out.items[0].frame == missing);
    OA_CHECK(!out.items[0].fresh);
    OA_CHECK(out.items[0].from_id == 19 && out.items[0].to_id == 27);
}

/// Checks both passes of a split, including all tick stamps and frame-relative references.
void check_split() {
    for (const auto& sample : split_frame_cases) {
        net::PeerRecords ring{};
        ring.spread_base = sample.queue_previous;
        ring.requeue_count = sample.queue_retries;
        ring.from_id = sample.queue_sender;
        ring.to_id = sample.queue_target;
        ring.count = static_cast<uint16_t>(sample.ring_used);
        ring.read_index = static_cast<uint16_t>(sample.ring_read);
        ring.write_index = static_cast<int16_t>(sample.ring_write);
        ring.records[511] = {
            static_cast<int32_t>(sample.ring_last_tick),
            static_cast<uint16_t>(sample.ring_last_data.offset),
            static_cast<uint16_t>(sample.ring_last_length)
        };

        KingdomsRecordQueue queue{};
        queue.last_tick = sample.queue_previous;
        queue.copy_capacity = sample.queue_capacity;
        queue.requeue_count = sample.queue_retries;
        queue.from_id = static_cast<int32_t>(sample.queue_sender);
        queue.to_id = static_cast<int32_t>(sample.queue_target);
        KingdomsRecordRing expected{};
        expected.count = static_cast<int32_t>(sample.ring_used);
        expected.read_index = static_cast<int32_t>(sample.ring_read);
        expected.write_index = sample.ring_write;
        // The first five slots start at the copy's base. Only their relative positions change.
        expected.slots[511] = {
            static_cast<int32_t>(sample.ring_last_tick),
            static_cast<uint32_t>(sample.ring_last_data.offset),
            sample.ring_last_length
        };
        std::array<uint8_t, 20> copy{};
        apply(expected, split_frame_ring, split_frame_changes, sample);
        apply(queue, split_frame_queue, split_frame_changes, sample);
        apply(copy, split_frame_copy, split_frame_changes, sample);
        net::UnpackOutcome outcome{};
        OA_CHECK(
            net_unpack_received_frame(
                ring,
                std::span{sample.frame_data}.first(sample.length),
                sample.tick,
                sample.source,
                sample.destination,
                sample.fresh != 0,
                outcome
            ) == net::WireError::ok
        );
        OA_CHECK((outcome == net::UnpackOutcome::unpacked) == (sample.result != 0));
        OA_CHECK(ring.spread_base == queue.last_tick);
        OA_CHECK(ring.requeue_count == queue.requeue_count);
        OA_CHECK(ring.from_id == static_cast<uint32_t>(queue.from_id));
        OA_CHECK(ring.to_id == static_cast<uint32_t>(queue.to_id));
        OA_CHECK(std::equal(copy.begin(), copy.end(), ring.copy));
        OA_CHECK(ring.count == expected.count);
        OA_CHECK(ring.read_index == expected.read_index);
        OA_CHECK(ring.write_index == expected.write_index);
        for (std::size_t i = 0; i < 512; ++i) {
            OA_CHECK(ring.records[i].tick_stamp == expected.slots[i].tick);
            OA_CHECK(ring.records[i].offset == expected.slots[i].record);
            OA_CHECK(ring.records[i].length == expected.slots[i].length);
        }
    }
}

/// Checks that the surplus unit state gives way before the first and last other records.
void check_full_ring() {
    std::array<uint8_t, 521> frame{};
    frame.fill(0x14);
    constexpr uint8_t prefix[] = {0xfe, 0xff, 0xff, 0xff, 0x2d, 3, 0, 0x2c, 3, 0};
    std::ranges::copy(prefix, frame.begin());
    for (bool fresh : {false, true}) {
        net::PeerRecords ring{};
        ring.spread_base = 20;
        net::UnpackOutcome outcome{};
        OA_CHECK(
            net_unpack_received_frame(ring, frame, 21, 37, 18, fresh, outcome) == net::WireError::ok
        );
        OA_CHECK(ring.count == 512);
        OA_CHECK(ring.write_index == 511);
        OA_CHECK(ring.records[0].offset == 4);
        OA_CHECK(ring.records[0].length == 3);
        OA_CHECK(ring.records[0].tick_stamp == 21);
        OA_CHECK(ring.records[1].offset == 10);
        OA_CHECK(ring.records[511].offset == 520);
        OA_CHECK(ring.records[511].length == 1);
        OA_CHECK(ring.records[511].tick_stamp == (fresh ? 22 : 21));
    }
    net::PeerRecords ring{};
    net::UnpackOutcome outcome{};
    constexpr uint8_t invalid[] = {0xfe, 0xff, 0xff, 0xff, 0x2e, 0, 0};
    OA_CHECK(
        net_unpack_received_frame(ring, invalid, 21, 37, 18, true, outcome) ==
        net::WireError::zero_length_record
    );
    OA_CHECK(ring.count == 0);
}

/// Checks the due window, tick zero and the wrap from the final ring slot.
void check_due() {
    for (const auto& sample : due_record_cases) {
        net::PeerRecords ring{};
        ring.count = static_cast<uint16_t>(sample.ring_count);
        ring.read_index = static_cast<uint16_t>(sample.ring_read);
        ring.write_index = static_cast<int16_t>(sample.ring_write);
        ring.from_id = sample.receiver_from;
        ring.to_id = sample.receiver_to;
        std::ranges::copy(sample.body_data, ring.copy);
        ring.records[ring.read_index] = {
            sample.ring_stamp, 0, static_cast<uint16_t>(sample.ring_length)
        };
        KingdomsRecordRing expected{};
        expected.count = static_cast<int32_t>(sample.ring_count);
        expected.read_index = static_cast<int32_t>(sample.ring_read);
        KingdomsNetSession session{};
        std::array<uint8_t, 8> packet{};
        uint32_t size = sample.size_capacity;
        apply(expected, due_record_ring, due_record_changes, sample);
        apply(session, due_record_session, due_record_changes, sample);
        apply(packet, due_record_packet, due_record_changes, sample);
        apply(size, due_record_size, due_record_changes, sample);
        const auto& clock = due_record_calls[sample.first_call];
        const uint8_t* data = nullptr;
        uint16_t length = 0;
        const bool got =
            net::pop_due_record(&ring, static_cast<int32_t>(clock.result.offset), &data, &length);
        OA_CHECK(got == (sample.result == 0));
        OA_CHECK(ring.count == expected.count);
        OA_CHECK(ring.read_index == expected.read_index);
        if (got) {
            OA_CHECK(length == size);
            OA_CHECK(ring.from_id == session.receive_from);
            OA_CHECK(ring.to_id == session.receive_to);
            OA_CHECK(length <= packet.size());
            OA_CHECK(data != nullptr);
            if (data && length <= packet.size())
                OA_CHECK(std::equal(data, data + length, packet.begin()));
        } else {
            OA_CHECK(data == nullptr);
            OA_CHECK(length == 0);
        }
    }
}
} // namespace

int main() {
    check_join();
    check_send();
    check_peers();
    check_sequence();
    check_split();
    check_full_ring();
    check_due();
    OA_CHECK(not_implemented_receive().size() == 9);
    return oa::test::check_exit_status();
}
