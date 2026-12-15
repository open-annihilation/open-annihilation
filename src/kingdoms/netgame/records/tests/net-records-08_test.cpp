// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Unit catalogue negotiation and the rotating unit-state bit stream.
#include "oa/kingdoms/netgame/records.hpp"
#include "oa/test/check.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstdint>
#include <cstring>
#include <memory>
#include <span>
#include <string_view>
#include <vector>

#ifndef _WIN32
#include <csignal>
#include <cstdio>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {
using namespace oa::kingdoms;
using namespace oa::kingdoms::netgame::records;
namespace net = oa::netgame;

// Reference cases, generated: set tnsxjxsykx, 2 cases. Do not edit by hand.
enum InitialBuffer : int8_t { initial_exchange, initial_game, initial_mission, initial_info };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct InitialRef {
    int8_t buffer{};
    int64_t offset{};
};

struct InitialCase {
    InitialRef p_exchange{};
    uint32_t exchange_local{};
    uint32_t exchange_sender{};
    uint32_t exchange_cursor{};
    uint8_t exchange_done{};
    uint8_t exchange_ack{};
    uint8_t exchange_last{};
    InitialRef exchange_start{};
    InitialRef exchange_finish{};
    InitialRef game_mission{};
    uint32_t game_used0{};
    uint32_t game_id0{};
    uint8_t game_status0{};
    InitialRef game_info0{};
    uint32_t game_used9{};
    uint32_t game_id9{};
    uint8_t game_status9{};
    InitialRef game_info9{};
    uint32_t game_used10{};
    uint32_t game_id10{};
    uint8_t game_status10{};
    InitialRef game_info10{};
    int32_t mission_kind{};
    uint8_t info_role{};
    InitialRef root{};
    InitialRef result{};
    /// Index into initial_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into initial_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr InitialCase initial_cases[] = {
    {{initial_exchange, 0},
     0u,
     0u,
     11u,
     1u,
     0u,
     0u,
     {-1, 0},
     {-1, 0},
     {initial_mission, 0},
     1u,
     47u,
     2u,
     {initial_info, 0},
     1u,
     79u,
     1u,
     {initial_info, 0},
     1u,
     81u,
     3u,
     {initial_info, 0},
     3,
     1u,
     {initial_game, 0},
     {initial_exchange, 0},
     0,
     16,
     0,
     1},
    {{initial_exchange, 0},
     2u,
     2u,
     0u,
     0u,
     1u,
     0u,
     {-1, 0},
     {-1, 0},
     {initial_mission, 0},
     1u,
     47u,
     1u,
     {initial_info, 0},
     1u,
     79u,
     3u,
     {initial_info, 0},
     1u,
     81u,
     3u,
     {initial_info, 0},
     2,
     1u,
     {initial_game, 0},
     {initial_exchange, 0},
     16,
     15,
     1,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct InitialChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr InitialChange initial_changes[] = {
    {initial_exchange, 0, 0x38},   {initial_exchange, 16, 0x38},  {initial_exchange, 32, 0x38},
    {initial_exchange, 48, 0x38},  {initial_exchange, 64, 0x38},  {initial_exchange, 80, 0x38},
    {initial_exchange, 96, 0x38},  {initial_exchange, 112, 0x38}, {initial_exchange, 128, 0x38},
    {initial_exchange, 144, 0x38}, {initial_exchange, 160, 0x00}, {initial_exchange, 169, 0x01},
    {initial_exchange, 179, 0x01}, {initial_exchange, 180, 0x09}, {initial_exchange, 184, 0x4f},
    {initial_exchange, 188, 0x00}, {initial_exchange, 0, 0x38},   {initial_exchange, 16, 0x38},
    {initial_exchange, 32, 0x38},  {initial_exchange, 48, 0x38},  {initial_exchange, 64, 0x38},
    {initial_exchange, 80, 0x38},  {initial_exchange, 96, 0x38},  {initial_exchange, 112, 0x38},
    {initial_exchange, 128, 0x38}, {initial_exchange, 144, 0x38}, {initial_exchange, 160, 0x01},
    {initial_exchange, 170, 0x01}, {initial_exchange, 179, 0x00}, {initial_exchange, 180, 0x00},
    {initial_exchange, 184, 0x00},
};

enum InitialCalled : uint8_t { initial_calls_collect };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct InitialCall {
    InitialCalled called{};
    uint8_t argument_count{};
    InitialRef arguments[1]{};
    InitialRef result{};
};

inline constexpr InitialCall initial_calls[] = {
    {initial_calls_collect, 1, {{initial_exchange, 144}}, {-1, 0}},
    {initial_calls_collect, 1, {{initial_exchange, 0}}, {-1, 0}},
};
// End of reference cases tnsxjxsykx.

// Reference cases, generated: set hmymksggry, 2 cases. Do not edit by hand.
enum StartBuffer : int8_t { start_exchange, start_game, start_mission, start_info };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct StartRef {
    int8_t buffer{};
    int64_t offset{};
};

struct StartCase {
    uint32_t exchange_local{};
    uint32_t exchange_sender{};
    uint32_t exchange_cursor{};
    uint8_t exchange_done{};
    uint8_t exchange_ack{};
    uint8_t exchange_last{};
    StartRef exchange_start{};
    StartRef exchange_finish{};
    StartRef game_mission{};
    uint32_t game_used0{};
    uint32_t game_id0{};
    uint8_t game_status0{};
    StartRef game_info0{};
    uint32_t game_used9{};
    uint32_t game_id9{};
    uint8_t game_status9{};
    StartRef game_info9{};
    uint32_t game_used10{};
    uint32_t game_id10{};
    uint8_t game_status10{};
    StartRef game_info10{};
    int32_t mission_kind{};
    uint8_t info_role{};
    StartRef root{};
    StartRef active{};
    /// Index into start_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into start_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr StartCase start_cases[] = {
    {0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     {-1, 0},
     {-1, 0},
     {start_mission, 0},
     1u,
     47u,
     1u,
     {start_info, 0},
     1u,
     79u,
     3u,
     {start_info, 0},
     1u,
     81u,
     3u,
     {start_info, 0},
     3,
     1u,
     {start_game, 0},
     {-1, 0},
     0,
     13,
     0,
     2},
    {0u,
     0u,
     5u,
     0u,
     0u,
     0u,
     {-1, 0},
     {-1, 0},
     {start_mission, 0},
     1u,
     47u,
     1u,
     {start_info, 0},
     1u,
     79u,
     3u,
     {start_info, 0},
     1u,
     81u,
     3u,
     {start_info, 0},
     3,
     1u,
     {start_game, 0},
     {start_exchange, 0},
     13,
     0,
     2,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct StartChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr StartChange start_changes[] = {
    {start_exchange, 0, 0x38},
    {start_exchange, 16, 0x38},
    {start_exchange, 32, 0x38},
    {start_exchange, 48, 0x38},
    {start_exchange, 64, 0x38},
    {start_exchange, 80, 0x38},
    {start_exchange, 96, 0x38},
    {start_exchange, 112, 0x38},
    {start_exchange, 128, 0x38},
    {start_exchange, 144, 0x38},
    {start_exchange, 160, 0x01},
    {start_exchange, 170, 0x01},
    {start_exchange, 184, 0x2f},
};

enum StartCalled : uint8_t { start_calls_allocate, start_calls_collect };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct StartCall {
    StartCalled called{};
    uint8_t argument_count{};
    StartRef arguments[1]{};
    StartRef result{};
};

inline constexpr StartCall start_calls[] = {
    {start_calls_allocate, 1, {{-1, 192}}, {start_exchange, 0}},
    {start_calls_collect, 1, {{start_exchange, 0}}, {-1, 0}},
};
// End of reference cases hmymksggry.

// Reference cases, generated: set qnzhqgsnkp, 2 cases. Do not edit by hand.
enum StopBuffer : int8_t { stop_exchange };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct StopRef {
    int8_t buffer{};
    int64_t offset{};
};

struct StopCase {
    uint32_t exchange_local{};
    uint32_t exchange_sender{};
    uint32_t exchange_cursor{};
    uint8_t exchange_done{};
    uint8_t exchange_ack{};
    uint8_t exchange_last{};
    StopRef exchange_start{};
    StopRef exchange_finish{};
    StopRef active{};
    /// Index into stop_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr StopCase stop_cases[] = {
    {0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {stop_exchange, 0}, 0, 2},
    {0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 2, 0},
};

enum StopCalled : uint8_t { stop_calls_destroy, stop_calls_release };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct StopCall {
    StopCalled called{};
    uint8_t argument_count{};
    StopRef arguments[1]{};
    StopRef result{};
};

inline constexpr StopCall stop_calls[] = {
    {stop_calls_destroy, 1, {{stop_exchange, 0}}, {-1, 0}},
    {stop_calls_release, 1, {{stop_exchange, 0}}, {-1, 0}},
};
// End of reference cases qnzhqgsnkp.

// Reference cases, generated: set qvynpqmsvs, 8 cases. Do not edit by hand.
enum PendingBuffer : int8_t { pending_exchange, pending_game, pending_mission, pending_info };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PendingRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PendingCase {
    PendingRef p_exchange{};
    uint32_t exchange_local{};
    uint32_t exchange_sender{};
    uint32_t exchange_cursor{};
    uint8_t exchange_done{};
    uint8_t exchange_ack{};
    uint8_t exchange_last{};
    PendingRef exchange_start{};
    PendingRef exchange_finish{};
    PendingRef game_mission{};
    uint32_t game_used0{};
    uint32_t game_id0{};
    uint8_t game_status0{};
    PendingRef game_info0{};
    uint32_t game_used9{};
    uint32_t game_id9{};
    uint8_t game_status9{};
    PendingRef game_info9{};
    uint32_t game_used10{};
    uint32_t game_id10{};
    uint8_t game_status10{};
    PendingRef game_info10{};
    int32_t mission_kind{};
    uint8_t info_role{};
    PendingRef root{};
    PendingRef result{};
};

inline constexpr PendingCase pending_cases[] = {
    {{pending_exchange, 0},
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     {-1, 0},
     {-1, 0},
     {pending_mission, 0},
     1u,
     47u,
     1u,
     {pending_info, 0},
     1u,
     79u,
     3u,
     {pending_info, 0},
     1u,
     81u,
     3u,
     {pending_info, 0},
     3,
     1u,
     {pending_game, 0},
     {pending_game, 9304}},
    {{pending_exchange, 0},
     0u,
     0u,
     0u,
     1u,
     0u,
     0u,
     {-1, 0},
     {-1, 0},
     {pending_mission, 0},
     1u,
     47u,
     1u,
     {pending_info, 0},
     1u,
     79u,
     3u,
     {pending_info, 0},
     1u,
     81u,
     3u,
     {pending_info, 0},
     3,
     1u,
     {pending_game, 0},
     {pending_game, 11752}},
    {{pending_exchange, 0},
     0u,
     0u,
     0u,
     1u,
     0u,
     1u,
     {-1, 0},
     {-1, 0},
     {pending_mission, 0},
     1u,
     47u,
     1u,
     {pending_info, 0},
     1u,
     79u,
     3u,
     {pending_info, 0},
     1u,
     81u,
     3u,
     {pending_info, 0},
     3,
     1u,
     {pending_game, 0},
     {-1, 0}},
    {{pending_exchange, 0},
     0u,
     0u,
     0u,
     1u,
     0u,
     0u,
     {-1, 0},
     {-1, 0},
     {pending_mission, 0},
     1u,
     47u,
     1u,
     {pending_info, 0},
     1u,
     79u,
     3u,
     {pending_info, 0},
     1u,
     81u,
     3u,
     {pending_info, 0},
     3,
     2u,
     {pending_game, 0},
     {-1, 0}},
    {{pending_exchange, 0},
     0u,
     0u,
     0u,
     1u,
     0u,
     0u,
     {-1, 0},
     {-1, 0},
     {pending_mission, 0},
     1u,
     47u,
     1u,
     {pending_info, 0},
     0u,
     79u,
     3u,
     {pending_info, 0},
     1u,
     81u,
     3u,
     {pending_info, 0},
     3,
     1u,
     {pending_game, 0},
     {-1, 0}},
    {{pending_exchange, 0},
     0u,
     0u,
     0u,
     1u,
     0u,
     0u,
     {-1, 0},
     {-1, 0},
     {pending_mission, 0},
     1u,
     47u,
     1u,
     {pending_info, 0},
     1u,
     79u,
     2u,
     {pending_info, 0},
     1u,
     81u,
     3u,
     {pending_info, 0},
     3,
     1u,
     {pending_game, 0},
     {-1, 0}},
    {{pending_exchange, 0},
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     {-1, 0},
     {-1, 0},
     {pending_mission, 0},
     1u,
     47u,
     1u,
     {pending_info, 0},
     1u,
     79u,
     3u,
     {pending_info, 0},
     1u,
     81u,
     3u,
     {pending_info, 0},
     2,
     1u,
     {pending_game, 0},
     {-1, 0}},
    {{pending_exchange, 0},
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     {-1, 0},
     {-1, 0},
     {pending_mission, 0},
     1u,
     47u,
     2u,
     {pending_info, 0},
     1u,
     79u,
     1u,
     {pending_info, 0},
     1u,
     81u,
     3u,
     {pending_info, 0},
     3,
     1u,
     {pending_game, 0},
     {pending_game, 11752}},
};
// End of reference cases qvynpqmsvs.

// Reference cases, generated: set zngrtrnxmw, 3 cases. Do not edit by hand.
enum ReadyBuffer : int8_t { ready_exchange, ready_game, ready_mission, ready_info };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ReadyRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ReadyCase {
    ReadyRef p_exchange{};
    uint32_t exchange_local{};
    uint32_t exchange_sender{};
    uint32_t exchange_cursor{};
    uint8_t exchange_done{};
    uint8_t exchange_ack{};
    uint8_t exchange_last{};
    ReadyRef exchange_start{};
    ReadyRef exchange_finish{};
    ReadyRef game_mission{};
    uint32_t game_used0{};
    uint32_t game_id0{};
    uint8_t game_status0{};
    ReadyRef game_info0{};
    uint32_t game_used9{};
    uint32_t game_id9{};
    uint8_t game_status9{};
    ReadyRef game_info9{};
    uint32_t game_used10{};
    uint32_t game_id10{};
    uint8_t game_status10{};
    ReadyRef game_info10{};
    int32_t mission_kind{};
    uint8_t info_role{};
    ReadyRef root{};
    uint8_t result{};
};

inline constexpr ReadyCase ready_cases[] = {
    {{ready_exchange, 0},
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     {-1, 0},
     {-1, 0},
     {ready_mission, 0},
     1u,
     47u,
     1u,
     {ready_info, 0},
     1u,
     79u,
     3u,
     {ready_info, 0},
     1u,
     81u,
     3u,
     {ready_info, 0},
     3,
     1u,
     {ready_game, 0},
     0u},
    {{ready_exchange, 0},
     0u,
     0u,
     0u,
     1u,
     0u,
     0u,
     {-1, 0},
     {-1, 0},
     {ready_mission, 0},
     1u,
     47u,
     1u,
     {ready_info, 0},
     1u,
     79u,
     3u,
     {ready_info, 0},
     1u,
     81u,
     3u,
     {ready_info, 0},
     3,
     1u,
     {ready_game, 0},
     0u},
    {{ready_exchange, 0},
     0u,
     0u,
     0u,
     1u,
     0u,
     1u,
     {-1, 0},
     {-1, 0},
     {ready_mission, 0},
     1u,
     47u,
     1u,
     {ready_info, 0},
     1u,
     79u,
     3u,
     {ready_info, 0},
     1u,
     81u,
     3u,
     {ready_info, 0},
     3,
     1u,
     {ready_game, 0},
     1u},
};
// End of reference cases zngrtrnxmw.

// Reference cases, generated: set xgvhswjpzn, 4 cases. Do not edit by hand.
enum WaitingBuffer : int8_t { waiting_exchange, waiting_game, waiting_mission, waiting_info };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct WaitingRef {
    int8_t buffer{};
    int64_t offset{};
};

struct WaitingCase {
    uint32_t exchange_local{};
    uint32_t exchange_sender{};
    uint32_t exchange_cursor{};
    uint8_t exchange_done{};
    uint8_t exchange_ack{};
    uint8_t exchange_last{};
    WaitingRef exchange_start{};
    WaitingRef exchange_finish{};
    WaitingRef game_mission{};
    uint32_t game_used0{};
    uint32_t game_id0{};
    uint8_t game_status0{};
    WaitingRef game_info0{};
    uint32_t game_used9{};
    uint32_t game_id9{};
    uint8_t game_status9{};
    WaitingRef game_info9{};
    uint32_t game_used10{};
    uint32_t game_id10{};
    uint8_t game_status10{};
    WaitingRef game_info10{};
    int32_t mission_kind{};
    uint8_t info_role{};
    WaitingRef root{};
    WaitingRef active{};
    WaitingRef result{};
};

inline constexpr WaitingCase waiting_cases[] = {
    {0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     {-1, 0},
     {-1, 0},
     {waiting_mission, 0},
     1u,
     47u,
     1u,
     {waiting_info, 0},
     1u,
     79u,
     3u,
     {waiting_info, 0},
     1u,
     81u,
     3u,
     {waiting_info, 0},
     3,
     1u,
     {waiting_game, 0},
     {waiting_exchange, 0},
     {waiting_game, 9304}},
    {0u,
     0u,
     0u,
     1u,
     0u,
     0u,
     {-1, 0},
     {-1, 0},
     {waiting_mission, 0},
     1u,
     47u,
     1u,
     {waiting_info, 0},
     1u,
     79u,
     3u,
     {waiting_info, 0},
     1u,
     81u,
     3u,
     {waiting_info, 0},
     3,
     1u,
     {waiting_game, 0},
     {waiting_exchange, 0},
     {waiting_game, 11752}},
    {0u,
     0u,
     0u,
     1u,
     0u,
     1u,
     {-1, 0},
     {-1, 0},
     {waiting_mission, 0},
     1u,
     47u,
     1u,
     {waiting_info, 0},
     1u,
     79u,
     3u,
     {waiting_info, 0},
     1u,
     81u,
     3u,
     {waiting_info, 0},
     3,
     1u,
     {waiting_game, 0},
     {waiting_exchange, 0},
     {-1, 0}},
    {0u,      0u,     0u, 0u, 0u,      0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, 0u, 0u,
     {-1, 0}, 0u,     0u, 0u, {-1, 0}, 0u, 0u,      0u,      {-1, 0}, 0,  0u, {waiting_game, 0},
     {-1, 0}, {-1, 0}},
};
// End of reference cases xgvhswjpzn.

// Reference cases, generated: set ksqyxjgspt, 6 cases. Do not edit by hand.
enum ChecksumBuffer : int8_t { checksum_exchange, checksum_names, checksum_text };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ChecksumRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ChecksumCase {
    ChecksumRef p_exchange{};
    uint8_t seat{};
    uint32_t exchange_local{};
    uint32_t exchange_sender{};
    uint32_t exchange_cursor{};
    uint8_t exchange_done{};
    uint8_t exchange_ack{};
    uint8_t exchange_last{};
    ChecksumRef exchange_start{};
    ChecksumRef exchange_finish{};
    uint32_t result{};
};

inline constexpr ChecksumCase checksum_cases[] = {
    {{checksum_exchange, 0}, 0u, 0u, 0u, 0u, 0u, 0u, 0u, {-1, 0}, {-1, 0}, 0u},
    {{checksum_exchange, 0},
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     {checksum_names, 0},
     {checksum_names, 4},
     54460417u},
    {{checksum_exchange, 0},
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     {checksum_names, 0},
     {checksum_names, 8},
     221970434u},
    {{checksum_exchange, 0},
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     {checksum_names, 0},
     {checksum_names, 32},
     272367624u},
    {{checksum_exchange, 0},
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     {checksum_names, 0},
     {checksum_names, 36},
     373030921u},
    {{checksum_exchange, 0},
     1u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     {checksum_names, 0},
     {checksum_names, 8},
     0u},
};
// End of reference cases ksqyxjgspt.

// Reference cases, generated: set jxhpvghqjy, 8 cases. Do not edit by hand.
enum SendNamesBuffer : int8_t {
    send_names_exchange,
    send_names_names,
    send_names_text,
    send_names_game,
    send_names_mission,
    send_names_info
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SendNamesRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SendNamesCase {
    SendNamesRef p_exchange{};
    uint32_t exchange_local{};
    uint32_t exchange_sender{};
    uint32_t exchange_cursor{};
    uint8_t exchange_done{};
    uint8_t exchange_ack{};
    uint8_t exchange_last{};
    SendNamesRef exchange_start{};
    SendNamesRef exchange_finish{};
    SendNamesRef game_mission{};
    uint32_t game_used0{};
    uint32_t game_id0{};
    uint8_t game_status0{};
    SendNamesRef game_info0{};
    uint32_t game_used9{};
    uint32_t game_id9{};
    uint8_t game_status9{};
    SendNamesRef game_info9{};
    uint32_t game_used10{};
    uint32_t game_id10{};
    uint8_t game_status10{};
    SendNamesRef game_info10{};
    int32_t mission_kind{};
    uint8_t info_role{};
    SendNamesRef root{};
    /// Index into send_names_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into send_names_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr SendNamesCase send_names_cases[] = {
    {{send_names_exchange, 0},
     0u,
     47u,
     0u,
     0u,
     0u,
     0u,
     {send_names_names, 0},
     {send_names_names, 36},
     {send_names_mission, 0},
     1u,
     47u,
     1u,
     {send_names_info, 0},
     1u,
     79u,
     3u,
     {send_names_info, 0},
     1u,
     81u,
     3u,
     {send_names_info, 0},
     3,
     1u,
     {send_names_game, 0},
     0,
     1,
     0,
     1},
    {{send_names_exchange, 0},
     0u,
     47u,
     8u,
     0u,
     0u,
     0u,
     {send_names_names, 0},
     {send_names_names, 36},
     {send_names_mission, 0},
     1u,
     47u,
     1u,
     {send_names_info, 0},
     1u,
     79u,
     3u,
     {send_names_info, 0},
     1u,
     81u,
     3u,
     {send_names_info, 0},
     3,
     1u,
     {send_names_game, 0},
     1,
     1,
     1,
     1},
    {{send_names_exchange, 0},
     0u,
     47u,
     9u,
     0u,
     0u,
     0u,
     {send_names_names, 0},
     {send_names_names, 36},
     {send_names_mission, 0},
     1u,
     47u,
     1u,
     {send_names_info, 0},
     1u,
     79u,
     3u,
     {send_names_info, 0},
     1u,
     81u,
     3u,
     {send_names_info, 0},
     3,
     1u,
     {send_names_game, 0},
     2,
     1,
     2,
     1},
    {{send_names_exchange, 0},
     0u,
     47u,
     1u,
     0u,
     0u,
     0u,
     {send_names_names, 0},
     {send_names_names, 36},
     {send_names_mission, 0},
     1u,
     47u,
     1u,
     {send_names_info, 0},
     1u,
     79u,
     3u,
     {send_names_info, 0},
     1u,
     81u,
     3u,
     {send_names_info, 0},
     3,
     1u,
     {send_names_game, 0},
     3,
     0,
     3,
     1},
    {{send_names_exchange, 0},
     0u,
     47u,
     1u,
     0u,
     0u,
     0u,
     {send_names_names, 0},
     {send_names_names, 0},
     {send_names_mission, 0},
     1u,
     47u,
     1u,
     {send_names_info, 0},
     1u,
     79u,
     3u,
     {send_names_info, 0},
     1u,
     81u,
     3u,
     {send_names_info, 0},
     3,
     1u,
     {send_names_game, 0},
     3,
     1,
     4,
     1},
    {{send_names_exchange, 0},
     0u,
     47u,
     0u,
     0u,
     1u,
     0u,
     {send_names_names, 0},
     {send_names_names, 4},
     {send_names_mission, 0},
     1u,
     47u,
     1u,
     {send_names_info, 0},
     1u,
     79u,
     3u,
     {send_names_info, 0},
     1u,
     81u,
     3u,
     {send_names_info, 0},
     3,
     1u,
     {send_names_game, 0},
     4,
     0,
     5,
     1},
    {{send_names_exchange, 0},
     0u,
     47u,
     0u,
     0u,
     0u,
     0u,
     {send_names_names, 0},
     {send_names_names, 8},
     {send_names_mission, 0},
     1u,
     47u,
     1u,
     {send_names_info, 0},
     1u,
     79u,
     3u,
     {send_names_info, 0},
     1u,
     81u,
     3u,
     {send_names_info, 0},
     1,
     1u,
     {send_names_game, 0},
     4,
     0,
     6,
     0},
    {{send_names_exchange, 0},
     0u,
     47u,
     0u,
     0u,
     0u,
     0u,
     {send_names_names, 0},
     {send_names_names, 8},
     {send_names_mission, 0},
     1u,
     47u,
     1u,
     {send_names_info, 0},
     1u,
     79u,
     3u,
     {send_names_info, 0},
     1u,
     81u,
     3u,
     {send_names_info, 0},
     3,
     2u,
     {send_names_game, 0},
     4,
     0,
     6,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SendNamesChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr SendNamesChange send_names_changes[] = {
    {send_names_exchange, 188, 0x08},
    {send_names_exchange, 188, 0x09},
    {send_names_exchange, 188, 0x00},
    {send_names_exchange, 188, 0x00},
};

enum SendNamesCalled : uint8_t { send_names_calls_direct, send_names_calls_broadcast };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SendNamesCall {
    SendNamesCalled called{};
    uint8_t argument_count{};
    SendNamesRef arguments[4]{};
    SendNamesRef result{};
};

inline constexpr SendNamesCall send_names_calls[] = {
    {send_names_calls_broadcast, 3, {{-1, 47}, {-2, 0}, {-1, 29}}, {-1, 1}},
    {send_names_calls_broadcast, 3, {{-1, 47}, {-2, 0}, {-1, 9}}, {-1, 1}},
    {send_names_calls_broadcast, 3, {{-1, 47}, {-2, 0}, {-1, 29}}, {-1, 0}},
    {send_names_calls_broadcast, 3, {{-1, 47}, {-2, 0}, {-1, 30}}, {-1, 0}},
    {send_names_calls_broadcast, 3, {{-1, 47}, {-2, 0}, {-1, 4}}, {-1, 1}},
    {send_names_calls_direct, 4, {{-1, 47}, {-1, 79}, {-2, 0}, {-1, 3}}, {-1, 1}},
};
// End of reference cases jxhpvghqjy.

const std::vector<uint8_t> send_names_packets[] = {
    {0x2d, 0x1d, 0x00, 0x20, 0x41, 0x78, 0x65, 0x20, 0x42, 0x6c, 0x75, 0x65, 0x20, 0x43, 0x6f,
     0x6c, 0x64, 0x20, 0x64, 0x20, 0x65, 0x65, 0x20, 0x66, 0x20, 0x47, 0x20, 0x48, 0x00},
    {0x2d, 0x09, 0x00, 0x20, 0x6c, 0x61, 0x73, 0x74, 0x00},
    {0x2d, 0x1d, 0x00, 0x20, 0x41, 0x78, 0x65, 0x20, 0x42, 0x6c, 0x75, 0x65, 0x20, 0x43, 0x6f,
     0x6c, 0x64, 0x20, 0x64, 0x20, 0x65, 0x65, 0x20, 0x66, 0x20, 0x47, 0x20, 0x48, 0x00},
    {0x2d, 0x1e, 0x00, 0x20, 0x42, 0x6c, 0x75, 0x65, 0x20, 0x43, 0x6f, 0x6c, 0x64, 0x20, 0x64,
     0x20, 0x65, 0x65, 0x20, 0x66, 0x20, 0x47, 0x20, 0x48, 0x20, 0x6c, 0x61, 0x73, 0x74, 0x00},
    {0x2d, 0x04, 0x00, 0x00},
    {0x2d, 0x03, 0x00},
    {},
    {},
};

// Reference cases, generated: set jysnhwmhhk, 6 cases. Do not edit by hand.
enum ReceiveBuffer : int8_t { receive_exchange, receive_payload, receive_names, receive_text };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ReceiveRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ReceiveCase {
    ReceiveRef p_exchange{};
    uint8_t seat{};
    ReceiveRef p_payload{};
    uint32_t length{};
    uint32_t exchange_local{};
    uint32_t exchange_sender{};
    uint32_t exchange_cursor{};
    uint8_t exchange_done{};
    uint8_t exchange_ack{};
    uint8_t exchange_last{};
    ReceiveRef exchange_start{};
    ReceiveRef exchange_finish{};
    uint32_t payload_hash{};
    /// Index into receive_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr ReceiveCase receive_cases[] = {
    {{receive_exchange, 0},
     9u,
     {receive_payload, 0},
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     {-1, 0},
     {-1, 0},
     0u,
     0,
     1},
    {{receive_exchange, 0},
     9u,
     {receive_payload, 0},
     4u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     {-1, 0},
     {-1, 0},
     0u,
     1,
     1},
    {{receive_exchange, 0},
     9u,
     {receive_payload, 0},
     4u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     {-1, 0},
     {-1, 0},
     5u,
     2,
     0},
    {{receive_exchange, 0},
     9u,
     {receive_payload, 0},
     4u,
     0u,
     0u,
     0u,
     0u,
     1u,
     0u,
     {-1, 0},
     {-1, 0},
     0u,
     2,
     0},
    {{receive_exchange, 0},
     9u,
     {receive_payload, 0},
     4u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     {receive_names, 0},
     {receive_names, 8},
     221970434u,
     2,
     1},
    {{receive_exchange, 0},
     9u,
     {receive_payload, 0},
     4u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     {receive_names, 0},
     {receive_names, 8},
     0u,
     3,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ReceiveChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ReceiveChange receive_changes[] = {
    {receive_exchange, 169, 0x01},
    {receive_exchange, 179, 0x01},
    {receive_exchange, 179, 0x01},
};
// End of reference cases jysnhwmhhk.

// Reference cases, generated: set gvpwtknzrp, 1 case. Do not edit by hand.
enum TokensBuffer : int8_t {
    tokens_exchange,
    tokens_payload,
    tokens_thread,
    tokens_store,
    tokens_strings,
    tokens_game,
    tokens_mission,
    tokens_info
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct TokensRef {
    int8_t buffer{};
    int64_t offset{};
};

struct TokensCase {
    TokensRef p_exchange{};
    uint32_t seat{};
    TokensRef p_payload{};
    uint32_t length{};
    uint32_t exchange_local{};
    uint32_t exchange_sender{};
    uint32_t exchange_cursor{};
    uint8_t exchange_done{};
    uint8_t exchange_ack{};
    uint8_t exchange_last{};
    TokensRef exchange_start{};
    TokensRef exchange_finish{};
    TokensRef exchange_remote{};
    TokensRef exchange_remote_end{};
    TokensRef exchange_capacity{};
    TokensRef game_mission{};
    uint32_t game_used0{};
    uint32_t game_id0{};
    uint8_t game_status0{};
    TokensRef game_info0{};
    uint32_t game_used9{};
    uint32_t game_id9{};
    uint8_t game_status9{};
    TokensRef game_info9{};
    uint32_t game_used10{};
    uint32_t game_id10{};
    uint8_t game_status10{};
    TokensRef game_info10{};
    int32_t mission_kind{};
    uint8_t info_role{};
    TokensRef root{};
    /// Index into tokens_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into tokens_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr TokensCase tokens_cases[] = {
    {{tokens_exchange, 0},
     9u,
     {tokens_payload, 0},
     15u,
     0u,
     47u,
     0u,
     0u,
     0u,
     0u,
     {-1, 0},
     {-1, 0},
     {tokens_store, 0},
     {tokens_store, 0},
     {tokens_store, 28},
     {tokens_mission, 0},
     1u,
     47u,
     1u,
     {tokens_info, 0},
     1u,
     79u,
     3u,
     {tokens_info, 0},
     1u,
     81u,
     3u,
     {tokens_info, 0},
     3,
     1u,
     {tokens_game, 0},
     0,
     1,
     0,
     9},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct TokensChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr TokensChange tokens_changes[] = {
    {tokens_exchange, 152, 0x08},
};

enum TokensCalled : uint8_t {
    tokens_calls_duplicate,
    tokens_calls_thread,
    tokens_calls_allocate,
    tokens_calls_free,
    tokens_calls_direct
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct TokensCall {
    TokensCalled called{};
    uint8_t argument_count{};
    TokensRef arguments[4]{};
    TokensRef result{};
};

inline constexpr TokensCall tokens_calls[] = {
    {tokens_calls_duplicate, 1, {{tokens_payload, 0}}, {tokens_payload, 0}},
    {tokens_calls_thread, 0, {}, {tokens_thread, 0}},
    {tokens_calls_allocate, 1, {{-1, 8}}, {tokens_strings, 0}},
    {tokens_calls_thread, 0, {}, {tokens_thread, 0}},
    {tokens_calls_allocate, 1, {{-1, 9}}, {tokens_strings, 32}},
    {tokens_calls_thread, 0, {}, {tokens_thread, 0}},
    {tokens_calls_thread, 0, {}, {tokens_thread, 0}},
    {tokens_calls_free, 1, {{tokens_payload, 0}}, {-1, 0}},
    {tokens_calls_direct, 4, {{-1, 47}, {-1, 79}, {-2, 0}, {-1, 7}}, {-1, 1}},
};
// End of reference cases gvpwtknzrp.

const std::vector<uint8_t> tokens_packets[] = {
    {0x2d, 0x07, 0x00, 0x02, 0x00, 0x3b, 0x0d},
};

// Reference cases, generated: set qmyrzyhknz, 3 cases. Do not edit by hand.
enum AcceptNamesBuffer : int8_t {
    accept_names_exchange,
    accept_names_payload,
    accept_names_game,
    accept_names_mission,
    accept_names_info
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct AcceptNamesRef {
    int8_t buffer{};
    int64_t offset{};
};

struct AcceptNamesCase {
    AcceptNamesRef p_payload{};
    uint32_t seat{};
    uint32_t exchange_local{};
    uint32_t exchange_sender{};
    uint32_t exchange_cursor{};
    uint8_t exchange_done{};
    uint8_t exchange_ack{};
    uint8_t exchange_last{};
    AcceptNamesRef exchange_start{};
    AcceptNamesRef exchange_finish{};
    uint32_t payload_hash{};
    AcceptNamesRef game_mission{};
    uint32_t game_used0{};
    uint32_t game_id0{};
    uint8_t game_status0{};
    AcceptNamesRef game_info0{};
    uint32_t game_used9{};
    uint32_t game_id9{};
    uint8_t game_status9{};
    AcceptNamesRef game_info9{};
    uint32_t game_used10{};
    uint32_t game_id10{};
    uint8_t game_status10{};
    AcceptNamesRef game_info10{};
    int32_t mission_kind{};
    uint8_t info_role{};
    AcceptNamesRef root{};
    AcceptNamesRef active{};
    /// Index into accept_names_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into accept_names_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr AcceptNamesCase accept_names_cases[] = {
    {{accept_names_payload, 0},
     9u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     {-1, 0},
     {-1, 0},
     813u,
     {accept_names_mission, 0},
     1u,
     47u,
     1u,
     {accept_names_info, 0},
     1u,
     79u,
     3u,
     {accept_names_info, 0},
     1u,
     81u,
     3u,
     {accept_names_info, 0},
     3,
     1u,
     {accept_names_game, 0},
     {-1, 0},
     0,
     14,
     0,
     2},
    {{accept_names_payload, 0},
     9u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     {-1, 0},
     {-1, 0},
     1837u,
     {accept_names_mission, 0},
     1u,
     47u,
     1u,
     {accept_names_info, 0},
     1u,
     79u,
     3u,
     {accept_names_info, 0},
     1u,
     81u,
     3u,
     {accept_names_info, 0},
     3,
     1u,
     {accept_names_game, 0},
     {accept_names_exchange, 0},
     14,
     1,
     2,
     0},
    {{accept_names_payload, 0},
     9u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     {-1, 0},
     {-1, 0},
     813u,
     {accept_names_mission, 0},
     1u,
     47u,
     1u,
     {accept_names_info, 0},
     1u,
     79u,
     3u,
     {accept_names_info, 0},
     1u,
     81u,
     3u,
     {accept_names_info, 0},
     3,
     1u,
     {accept_names_game, 0},
     {accept_names_exchange, 0},
     15,
     1,
     2,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct AcceptNamesChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr AcceptNamesChange accept_names_changes[] = {
    {accept_names_exchange, 0, 0x38},
    {accept_names_exchange, 16, 0x38},
    {accept_names_exchange, 32, 0x38},
    {accept_names_exchange, 48, 0x38},
    {accept_names_exchange, 64, 0x38},
    {accept_names_exchange, 80, 0x38},
    {accept_names_exchange, 96, 0x38},
    {accept_names_exchange, 112, 0x38},
    {accept_names_exchange, 128, 0x38},
    {accept_names_exchange, 144, 0x38},
    {accept_names_exchange, 160, 0x01},
    {accept_names_exchange, 169, 0x01},
    {accept_names_exchange, 170, 0x01},
    {accept_names_exchange, 184, 0x2f},
    {accept_names_exchange, 179, 0x01},
    {accept_names_exchange, 169, 0x01},
};

enum AcceptNamesCalled : uint8_t { accept_names_calls_allocate, accept_names_calls_collect };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct AcceptNamesCall {
    AcceptNamesCalled called{};
    uint8_t argument_count{};
    AcceptNamesRef arguments[1]{};
    AcceptNamesRef result{};
};

inline constexpr AcceptNamesCall accept_names_calls[] = {
    {accept_names_calls_allocate, 1, {{-1, 192}}, {accept_names_exchange, 0}},
    {accept_names_calls_collect, 1, {{accept_names_exchange, 0}}, {-1, 0}},
};
// End of reference cases qmyrzyhknz.

// Reference cases, generated: set khnnmhyqnn, 2 cases. Do not edit by hand.
enum CommonBuffer : int8_t {
    common_exchange,
    common_names,
    common_text,
    common_out,
    common_output,
    common_game,
    common_mission,
    common_info
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CommonRef {
    int8_t buffer{};
    int64_t offset{};
};

struct CommonCase {
    CommonRef p_exchange{};
    CommonRef p_out{};
    uint32_t exchange_local{};
    uint32_t exchange_sender{};
    uint32_t exchange_cursor{};
    uint8_t exchange_done{};
    uint8_t exchange_ack{};
    uint8_t exchange_last{};
    CommonRef exchange_start{};
    CommonRef exchange_finish{};
    CommonRef exchange_remote{};
    CommonRef exchange_remote_end{};
    CommonRef exchange_capacity{};
    CommonRef out_start{};
    CommonRef out_finish{};
    CommonRef out_limit{};
    CommonRef game_mission{};
    uint32_t game_used0{};
    uint32_t game_id0{};
    uint8_t game_status0{};
    CommonRef game_info0{};
    uint32_t game_used9{};
    uint32_t game_id9{};
    uint8_t game_status9{};
    CommonRef game_info9{};
    uint32_t game_used10{};
    uint32_t game_id10{};
    uint8_t game_status10{};
    CommonRef game_info10{};
    int32_t mission_kind{};
    uint8_t info_role{};
    CommonRef root{};
    /// Index into common_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr CommonCase common_cases[] = {
    {{common_exchange, 0},
     {common_out, 0},
     0u,
     0u,
     0u,
     1u,
     0u,
     1u,
     {common_names, 0},
     {common_names, 8},
     {common_names, 40},
     {common_names, 44},
     {-1, 0},
     {common_output, 0},
     {common_output, 0},
     {common_output, 12},
     {common_mission, 0},
     1u,
     47u,
     1u,
     {common_info, 0},
     1u,
     79u,
     3u,
     {common_info, 0},
     1u,
     81u,
     3u,
     {common_info, 0},
     3,
     1u,
     {common_game, 0},
     0,
     1},
    {{common_exchange, 0},
     {common_out, 0},
     0u,
     0u,
     0u,
     1u,
     0u,
     1u,
     {common_names, 0},
     {common_names, 8},
     {common_names, 40},
     {common_names, 44},
     {-1, 0},
     {common_output, 0},
     {common_output, 0},
     {common_output, 12},
     {common_mission, 0},
     1u,
     47u,
     1u,
     {common_info, 0},
     1u,
     79u,
     3u,
     {common_info, 0},
     1u,
     81u,
     3u,
     {common_info, 0},
     3,
     2u,
     {common_game, 0},
     1,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct CommonChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr CommonChange common_changes[] = {
    {common_out, 8, 0x04},
    {common_out, 8, 0x08},
};
// End of reference cases khnnmhyqnn.

// Reference cases, generated: set yrvsztqnxg, 8 cases. Do not edit by hand.
enum SnapshotBuffer : int8_t {
    snapshot_writer,
    snapshot_packed,
    snapshot_unit,
    snapshot_definition,
    snapshot_motion,
    snapshot_carrier,
    snapshot_game
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SnapshotRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SnapshotCase {
    SnapshotRef p_writer{};
    SnapshotRef p_unit{};
    uint32_t writer_word{};
    uint32_t writer_bit{};
    uint32_t writer_capacity{};
    SnapshotRef writer_data{};
    uint16_t unit_type{};
    SnapshotRef unit_motion{};
    int32_t unit_x{};
    int32_t unit_y{};
    int32_t unit_z{};
    uint16_t unit_bank{};
    uint16_t unit_heading{};
    uint16_t unit_pitch{};
    SnapshotRef unit_carrier{};
    SnapshotRef unit_definition{};
    uint32_t unit_experience{};
    /// Bit pattern.
    uint32_t unit_build{};
    int16_t unit_health{};
    int8_t unit_piece{};
    uint8_t unit_activity{};
    int32_t unit_speed{};
    uint32_t unit_flags{};
    int32_t definition_max{};
    int32_t definition_step{};
    int32_t motion_along{};
    int32_t motion_cross{};
    int32_t motion_lateral{};
    int32_t motion_speed{};
    uint16_t motion_flags{};
    uint16_t carrier_slot{};
    uint32_t carrier_flags{};
    uint32_t game_width{};
    uint32_t game_tick{};
    SnapshotRef root{};
    /// Index into snapshot_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr SnapshotCase snapshot_cases[] = {
    {{snapshot_writer, 0},
     {-1, 0},
     0u,
     0u,
     32u,
     {snapshot_packed, 0},
     0u,
     {-1, 0},
     305463295,
     -65537,
     559165968,
     64786u,
     13432u,
     22153u,
     {-1, 0},
     {snapshot_definition, 0},
     731u,
     0x00000000u,
     -312,
     -7,
     139u,
     84567,
     0u,
     0,
     100,
     287454020,
     -56,
     17185,
     -3,
     0u,
     33605u,
     0u,
     8u,
     0u,
     {snapshot_game, 0},
     0,
     1},
    {{snapshot_writer, 0},
     {snapshot_unit, 0},
     0u,
     6u,
     32u,
     {snapshot_packed, 0},
     34u,
     {-1, 0},
     305463295,
     -65537,
     559165968,
     64786u,
     13432u,
     22153u,
     {-1, 0},
     {snapshot_definition, 0},
     731u,
     0x00000000u,
     -312,
     -7,
     139u,
     84567,
     0u,
     0,
     100,
     287454020,
     -56,
     17185,
     -3,
     0u,
     33605u,
     0u,
     10u,
     0u,
     {snapshot_game, 0},
     1,
     1},
    {{snapshot_writer, 0},
     {snapshot_unit, 0},
     0u,
     23u,
     32u,
     {snapshot_packed, 0},
     133u,
     {-1, 0},
     305463295,
     -65537,
     559165968,
     64786u,
     13432u,
     22153u,
     {-1, 0},
     {snapshot_definition, 0},
     731u,
     0x00000000u,
     -312,
     -7,
     139u,
     84567,
     285212672u,
     0,
     100,
     287454020,
     -56,
     17185,
     -3,
     0u,
     33605u,
     0u,
     8u,
     0u,
     {snapshot_game, 0},
     2,
     4},
    {{snapshot_writer, 0},
     {snapshot_unit, 0},
     0u,
     0u,
     32u,
     {snapshot_packed, 0},
     201u,
     {-1, 0},
     305463295,
     -65537,
     559165968,
     64786u,
     13432u,
     22153u,
     {-1, 0},
     {snapshot_definition, 0},
     731u,
     0x00000000u,
     -312,
     -7,
     139u,
     84567,
     16777216u,
     0,
     100,
     287454020,
     -56,
     17185,
     -3,
     0u,
     33605u,
     0u,
     9u,
     0u,
     {snapshot_game, 0},
     6,
     17},
    {{snapshot_writer, 0},
     {snapshot_unit, 0},
     0u,
     4u,
     32u,
     {snapshot_packed, 0},
     327u,
     {snapshot_motion, 0},
     305463295,
     -65537,
     559165968,
     64786u,
     13432u,
     22153u,
     {snapshot_carrier, 0},
     {snapshot_definition, 0},
     731u,
     0x3f400000u,
     -312,
     -7,
     139u,
     84567,
     16777218u,
     196608,
     100,
     287454020,
     -56,
     17185,
     -3,
     2049u,
     33605u,
     16777216u,
     10u,
     0u,
     {snapshot_game, 0},
     23,
     37},
    {{snapshot_writer, 0},
     {snapshot_unit, 0},
     0u,
     0u,
     32u,
     {snapshot_packed, 0},
     300u,
     {snapshot_motion, 0},
     305463295,
     -65537,
     559165968,
     64786u,
     13432u,
     22153u,
     {snapshot_carrier, 0},
     {snapshot_definition, 0},
     731u,
     0x3f800000u,
     -312,
     -7,
     139u,
     84567,
     16777217u,
     1,
     100,
     287454020,
     -56,
     17185,
     -3,
     4097u,
     33605u,
     0u,
     12u,
     0u,
     {snapshot_game, 0},
     60,
     36},
    {{snapshot_writer, 0},
     {snapshot_unit, 0},
     0u,
     22u,
     32u,
     {snapshot_packed, 0},
     456u,
     {snapshot_motion, 0},
     305463295,
     -65537,
     559165968,
     64786u,
     13432u,
     22153u,
     {-1, 0},
     {snapshot_definition, 0},
     731u,
     0x38d1b717u,
     -312,
     -7,
     139u,
     84567,
     16777219u,
     100000,
     100,
     287454020,
     -56,
     17185,
     -3,
     6144u,
     33605u,
     0u,
     9u,
     0u,
     {snapshot_game, 0},
     96,
     34},
    {{snapshot_writer, 0},
     {snapshot_unit, 0},
     0u,
     0u,
     32u,
     {snapshot_packed, 0},
     1u,
     {-1, 0},
     305463295,
     -65537,
     559165968,
     64786u,
     13432u,
     22153u,
     {-1, 0},
     {snapshot_definition, 0},
     731u,
     0x7fc00000u,
     -312,
     -7,
     139u,
     84567,
     16777216u,
     -1,
     100,
     287454020,
     -56,
     17185,
     -3,
     0u,
     33605u,
     0u,
     8u,
     0u,
     {snapshot_game, 0},
     130,
     17},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SnapshotChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr SnapshotChange snapshot_changes[] = {
    {snapshot_writer, 4, 0x08},  {snapshot_writer, 4, 0x10},  {snapshot_writer, 0, 0x01},
    {snapshot_writer, 4, 0x00},  {snapshot_packed, 2, 0x80},  {snapshot_packed, 3, 0xc2},
    {snapshot_writer, 0, 0x03},  {snapshot_writer, 4, 0x19},  {snapshot_packed, 0, 0xc9},
    {snapshot_packed, 1, 0xd0},  {snapshot_packed, 2, 0x48},  {snapshot_packed, 3, 0xf8},
    {snapshot_packed, 4, 0xff},  {snapshot_packed, 5, 0x53},  {snapshot_packed, 6, 0x85},
    {snapshot_packed, 7, 0xd0},  {snapshot_packed, 8, 0x58},  {snapshot_packed, 9, 0xf5},
    {snapshot_packed, 10, 0x03}, {snapshot_packed, 11, 0xd9}, {snapshot_packed, 12, 0x1f},
    {snapshot_packed, 13, 0x60}, {snapshot_packed, 14, 0xf1}, {snapshot_writer, 0, 0x08},
    {snapshot_writer, 4, 0x1f},  {snapshot_packed, 0, 0x70},  {snapshot_packed, 1, 0x14},
    {snapshot_packed, 2, 0x1a},  {snapshot_packed, 3, 0x09},  {snapshot_packed, 4, 0xff},
    {snapshot_packed, 5, 0x7f},  {snapshot_packed, 6, 0xaa},  {snapshot_packed, 7, 0x10},
    {snapshot_packed, 8, 0x1a},  {snapshot_packed, 9, 0xab},  {snapshot_packed, 10, 0x7e},
    {snapshot_packed, 11, 0x15}, {snapshot_packed, 12, 0x17}, {snapshot_packed, 13, 0x0d},
    {snapshot_packed, 14, 0xf2}, {snapshot_packed, 15, 0x91}, {snapshot_packed, 16, 0xfd},
    {snapshot_packed, 17, 0x7f}, {snapshot_packed, 18, 0x17}, {snapshot_packed, 19, 0xaf},
    {snapshot_packed, 20, 0xff}, {snapshot_packed, 21, 0xff}, {snapshot_packed, 22, 0xff},
    {snapshot_packed, 23, 0x9f}, {snapshot_packed, 24, 0x68}, {snapshot_packed, 25, 0x46},
    {snapshot_packed, 26, 0x24}, {snapshot_packed, 27, 0x02}, {snapshot_packed, 28, 0xf9},
    {snapshot_packed, 29, 0xff}, {snapshot_packed, 30, 0xff}, {snapshot_packed, 31, 0x3f},
    {snapshot_packed, 32, 0x64}, {snapshot_packed, 33, 0x08}, {snapshot_packed, 35, 0x20},
    {snapshot_writer, 0, 0x08},  {snapshot_writer, 4, 0x1d},  {snapshot_packed, 0, 0x2c},
    {snapshot_packed, 1, 0x81},  {snapshot_packed, 2, 0x46},  {snapshot_packed, 3, 0xc2},
    {snapshot_packed, 4, 0xff},  {snapshot_packed, 5, 0x9f},  {snapshot_packed, 6, 0x2a},
    {snapshot_packed, 7, 0x84},  {snapshot_packed, 8, 0xc6},  {snapshot_packed, 9, 0xaa},
    {snapshot_packed, 10, 0x9f}, {snapshot_packed, 11, 0xaa}, {snapshot_packed, 13, 0x80},
    {snapshot_packed, 14, 0x7c}, {snapshot_packed, 15, 0x64}, {snapshot_packed, 16, 0xff},
    {snapshot_packed, 17, 0xff}, {snapshot_packed, 18, 0xc5}, {snapshot_packed, 19, 0xeb},
    {snapshot_packed, 20, 0xff}, {snapshot_packed, 21, 0xff}, {snapshot_packed, 22, 0xff},
    {snapshot_packed, 23, 0x27}, {snapshot_packed, 24, 0x9a}, {snapshot_packed, 25, 0x11},
    {snapshot_packed, 26, 0x89}, {snapshot_packed, 27, 0x40}, {snapshot_packed, 28, 0xfe},
    {snapshot_packed, 29, 0xff}, {snapshot_packed, 30, 0xff}, {snapshot_packed, 31, 0x0f},
    {snapshot_packed, 32, 0x19}, {snapshot_packed, 33, 0x02}, {snapshot_packed, 35, 0x10},
    {snapshot_writer, 0, 0x08},  {snapshot_writer, 4, 0x19},  {snapshot_packed, 3, 0x72},
    {snapshot_packed, 4, 0x34},  {snapshot_packed, 5, 0x12},  {snapshot_packed, 6, 0xfe},
    {snapshot_packed, 7, 0xff},  {snapshot_packed, 8, 0x54},  {snapshot_packed, 9, 0x21},
    {snapshot_packed, 10, 0x34}, {snapshot_packed, 11, 0x56}, {snapshot_packed, 12, 0xfd},
    {snapshot_packed, 13, 0xca}, {snapshot_packed, 14, 0x43}, {snapshot_packed, 15, 0xf6},
    {snapshot_packed, 16, 0x0f}, {snapshot_packed, 17, 0x58}, {snapshot_packed, 18, 0xbc},
    {snapshot_packed, 19, 0xfe}, {snapshot_packed, 20, 0xff}, {snapshot_packed, 21, 0xff},
    {snapshot_packed, 22, 0x7f}, {snapshot_packed, 23, 0xa2}, {snapshot_packed, 24, 0x19},
    {snapshot_packed, 25, 0x91}, {snapshot_packed, 26, 0x08}, {snapshot_packed, 27, 0xe4},
    {snapshot_packed, 28, 0xff}, {snapshot_packed, 29, 0xff}, {snapshot_packed, 30, 0xff},
    {snapshot_packed, 31, 0x90}, {snapshot_packed, 32, 0x21}, {snapshot_packed, 34, 0x80},
    {snapshot_packed, 35, 0x01}, {snapshot_writer, 0, 0x03},  {snapshot_writer, 4, 0x18},
    {snapshot_packed, 0, 0x01},  {snapshot_packed, 1, 0x68},  {snapshot_packed, 2, 0x24},
    {snapshot_packed, 3, 0xfc},  {snapshot_packed, 4, 0xff},  {snapshot_packed, 5, 0xa9},
    {snapshot_packed, 6, 0x42},  {snapshot_packed, 7, 0x68},  {snapshot_packed, 8, 0xac},
    {snapshot_packed, 9, 0xfa},  {snapshot_packed, 10, 0x81}, {snapshot_packed, 11, 0xec},
    {snapshot_packed, 12, 0x0f}, {snapshot_packed, 13, 0xb0}, {snapshot_packed, 14, 0x78},
};
// End of reference cases yrvsztqnxg.

// Reference cases, generated: set zsjmhtqttg, 10 cases. Do not edit by hand.
enum StateBuffer : int8_t {
    state_player,
    state_units,
    state_nav,
    state_options,
    state_settings,
    state_game
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct StateRef {
    int8_t buffer{};
    int64_t offset{};
};

struct StateCase {
    StateRef p_player{};
    uint32_t player_id{};
    uint32_t player_tick{};
    StateRef player_first{};
    StateRef player_last{};
    uint16_t player_base{};
    uint16_t player_limit{};
    uint8_t player_index{};
    uint16_t units_type0{};
    uint16_t units_slot0{};
    StateRef units_motion0{};
    StateRef units_seat0{};
    uint32_t units_flags0{};
    uint16_t units_type1{};
    uint16_t units_slot1{};
    StateRef units_motion1{};
    StateRef units_seat1{};
    uint32_t units_flags1{};
    uint16_t units_type2{};
    uint16_t units_slot2{};
    StateRef units_motion2{};
    StateRef units_seat2{};
    uint32_t units_flags2{};
    uint16_t units_type3{};
    uint16_t units_slot3{};
    StateRef units_motion3{};
    StateRef units_seat3{};
    uint32_t units_flags3{};
    StateRef nav_self{};
    StateRef nav_methods{};
    StateRef options_settings{};
    int32_t settings_modulus{};
    uint32_t game_width{};
    uint32_t game_tick{};
    StateRef root{};
    StateRef preferences{};
    int32_t cursor{};
    bool cursor_written{};
    int32_t cursor_after{};
    /// Index into state_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into state_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr StateCase state_cases[] = {
    {{state_player, 0},
     47u,
     7u,
     {state_units, 0},
     {state_units, 624},
     211u,
     0u,
     2u,
     42u,
     210u,
     {state_nav, 0},
     {state_player, 0},
     285212672u,
     0u,
     0u,
     {-1, 0},
     {-1, 0},
     0u,
     71u,
     215u,
     {state_nav, 0},
     {state_player, 0},
     285212672u,
     0u,
     0u,
     {-1, 0},
     {-1, 0},
     16777216u,
     {state_nav, 4},
     {state_nav, 16},
     {state_settings, 0},
     3,
     10u,
     256u,
     {state_game, 0},
     {state_options, 0},
     4,
     true,
     0,
     0,
     2,
     0,
     1},
    {{state_player, 0},
     47u,
     7u,
     {state_units, 0},
     {state_units, 624},
     211u,
     1u,
     2u,
     42u,
     210u,
     {state_nav, 0},
     {state_player, 0},
     285212672u,
     0u,
     0u,
     {-1, 0},
     {-1, 0},
     0u,
     71u,
     215u,
     {state_nav, 0},
     {state_player, 0},
     285212672u,
     0u,
     0u,
     {-1, 0},
     {-1, 0},
     16777216u,
     {state_nav, 4},
     {state_nav, 16},
     {state_settings, 0},
     3,
     8u,
     5u,
     {state_game, 0},
     {state_options, 0},
     -1,
     true,
     2,
     2,
     1,
     1,
     3},
    {{state_player, 0},
     47u,
     7u,
     {state_units, 0},
     {state_units, 624},
     211u,
     6u,
     2u,
     42u,
     210u,
     {state_nav, 0},
     {state_player, 0},
     285212672u,
     0u,
     0u,
     {-1, 0},
     {-1, 0},
     0u,
     71u,
     215u,
     {state_nav, 0},
     {state_player, 0},
     285212672u,
     0u,
     0u,
     {-1, 0},
     {-1, 0},
     16777216u,
     {state_nav, 4},
     {state_nav, 16},
     {state_settings, 0},
     3,
     9u,
     2u,
     {state_game, 0},
     {state_options, 0},
     2,
     true,
     0,
     3,
     1,
     4,
     2},
    {{state_player, 0},
     47u,
     7u,
     {state_units, 0},
     {state_units, 624},
     211u,
     7u,
     2u,
     42u,
     210u,
     {state_nav, 0},
     {state_player, 0},
     285212672u,
     0u,
     0u,
     {-1, 0},
     {-1, 0},
     0u,
     71u,
     215u,
     {state_nav, 0},
     {state_player, 0},
     285212672u,
     0u,
     0u,
     {-1, 0},
     {-1, 0},
     16777216u,
     {state_nav, 4},
     {state_nav, 16},
     {state_settings, 0},
     3,
     9u,
     3u,
     {state_game, 0},
     {state_options, 0},
     2,
     false,
     0,
     4,
     1,
     6,
     5},
    {{state_player, 0},
     47u,
     7u,
     {state_units, 0},
     {state_units, 624},
     211u,
     12u,
     2u,
     42u,
     210u,
     {state_nav, 0},
     {state_player, 0},
     285212672u,
     0u,
     0u,
     {-1, 0},
     {-1, 0},
     0u,
     71u,
     215u,
     {state_nav, 0},
     {state_player, 0},
     285212672u,
     0u,
     0u,
     {-1, 0},
     {-1, 0},
     16777216u,
     {state_nav, 4},
     {state_nav, 16},
     {state_settings, 0},
     3,
     9u,
     3u,
     {state_game, 0},
     {state_options, 0},
     0,
     false,
     0,
     5,
     1,
     11,
     5},
    {{state_player, 0},
     47u,
     7u,
     {state_units, 0},
     {state_units, 624},
     211u,
     13u,
     2u,
     42u,
     210u,
     {state_nav, 0},
     {state_player, 0},
     285212672u,
     0u,
     0u,
     {-1, 0},
     {-1, 0},
     0u,
     71u,
     215u,
     {state_nav, 0},
     {state_player, 0},
     285212672u,
     0u,
     0u,
     {-1, 0},
     {-1, 0},
     16777216u,
     {state_nav, 4},
     {state_nav, 16},
     {state_settings, 0},
     3,
     8u,
     0u,
     {state_game, 0},
     {state_options, 0},
     1,
     true,
     2,
     6,
     1,
     16,
     5},
    {{state_player, 0},
     47u,
     7u,
     {state_units, 0},
     {state_units, 624},
     211u,
     180u,
     2u,
     42u,
     210u,
     {state_nav, 0},
     {state_player, 0},
     285212672u,
     0u,
     0u,
     {-1, 0},
     {-1, 0},
     0u,
     71u,
     215u,
     {state_nav, 0},
     {state_player, 0},
     285212672u,
     0u,
     0u,
     {-1, 0},
     {-1, 0},
     16777216u,
     {state_nav, 4},
     {state_nav, 16},
     {state_settings, 0},
     3,
     31u,
     3u,
     {state_game, 0},
     {state_options, 0},
     0,
     false,
     0,
     7,
     1,
     21,
     31},
    {{state_player, 0},
     47u,
     7u,
     {state_units, 0},
     {state_units, 624},
     211u,
     180u,
     2u,
     42u,
     210u,
     {state_nav, 0},
     {state_player, 0},
     285212672u,
     0u,
     0u,
     {-1, 0},
     {-1, 0},
     0u,
     71u,
     215u,
     {state_nav, 0},
     {state_player, 0},
     285212672u,
     0u,
     0u,
     {-1, 0},
     {-1, 0},
     16777216u,
     {state_nav, 4},
     {state_nav, 16},
     {state_settings, 0},
     3,
     9u,
     3u,
     {state_game, 0},
     {state_options, 0},
     0,
     false,
     0,
     8,
     1,
     52,
     59},
    {{state_player, 0},
     47u,
     7u,
     {state_units, 0},
     {state_units, 624},
     211u,
     1u,
     2u,
     42u,
     210u,
     {-1, 0},
     {state_player, 0},
     285212672u,
     0u,
     0u,
     {-1, 0},
     {-1, 0},
     0u,
     71u,
     215u,
     {state_nav, 0},
     {state_player, 0},
     285212672u,
     0u,
     0u,
     {-1, 0},
     {-1, 0},
     16777216u,
     {state_nav, 4},
     {state_nav, 16},
     {state_settings, 0},
     3,
     8u,
     5u,
     {state_game, 0},
     {state_options, 0},
     -1,
     true,
     2,
     9,
     1,
     111,
     1},
    {{state_player, 0},
     47u,
     7u,
     {state_units, 0},
     {state_units, 624},
     211u,
     1u,
     2u,
     42u,
     210u,
     {state_nav, 0},
     {state_player, 0},
     0u,
     0u,
     0u,
     {-1, 0},
     {-1, 0},
     0u,
     71u,
     215u,
     {state_nav, 0},
     {state_player, 0},
     285212672u,
     0u,
     0u,
     {-1, 0},
     {-1, 0},
     16777216u,
     {state_nav, 4},
     {state_nav, 16},
     {state_settings, 0},
     3,
     8u,
     5u,
     {state_game, 0},
     {state_options, 0},
     -1,
     true,
     2,
     10,
     1,
     112,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct StateChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr StateChange state_changes[] = {
    {state_player, 24, 0x00},
    {state_player, 25, 0x01},
    {state_player, 24, 0x05},
    {state_player, 24, 0x02},
    {state_player, 24, 0x03},
    {state_player, 24, 0x03},
    {state_player, 24, 0x00},
    {state_player, 24, 0x03},
    {state_player, 24, 0x03},
    {state_player, 24, 0x05},
    {state_player, 24, 0x05},
};

enum StateCalled : uint8_t { state_calls_dirty, state_calls_write, state_calls_broadcast };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct StateCall {
    StateCalled called{};
    uint8_t argument_count{};
    StateRef arguments[3]{};
    StateRef result{};
};

inline constexpr StateCall state_calls[] = {
    {state_calls_broadcast, 3, {{-1, 47}, {-2, 0}, {-1, 11}}, {-1, 1}},
    {state_calls_dirty, 1, {{state_nav, 4}}, {-1, 1}},
    {state_calls_write, 2, {{state_nav, 4}, {-2, 0}}, {-1, 0}},
    {state_calls_broadcast, 3, {{-1, 47}, {-2, 0}, {-1, 14}}, {-1, 1}},
    {state_calls_dirty, 1, {{state_nav, 4}}, {-1, 0}},
    {state_calls_broadcast, 3, {{-1, 47}, {-2, 0}, {-1, 11}}, {-1, 1}},
    {state_calls_dirty, 1, {{state_nav, 4}}, {-1, 1}},
    {state_calls_write, 2, {{state_nav, 4}, {-2, 0}}, {-1, 0}},
    {state_calls_dirty, 1, {{state_nav, 4}}, {-1, 1}},
    {state_calls_write, 2, {{state_nav, 4}, {-2, 0}}, {-1, 0}},
    {state_calls_broadcast, 3, {{-1, 47}, {-2, 0}, {-1, 17}}, {-1, 1}},
    {state_calls_dirty, 1, {{state_nav, 4}}, {-1, 256}},
    {state_calls_write, 2, {{state_nav, 4}, {-2, 0}}, {-1, 0}},
    {state_calls_dirty, 1, {{state_nav, 4}}, {-1, 256}},
    {state_calls_write, 2, {{state_nav, 4}, {-2, 0}}, {-1, 0}},
    {state_calls_broadcast, 3, {{-1, 47}, {-2, 0}, {-1, 17}}, {-1, 1}},
    {state_calls_dirty, 1, {{state_nav, 4}}, {-1, 1}},
    {state_calls_write, 2, {{state_nav, 4}, {-2, 0}}, {-1, 0}},
    {state_calls_dirty, 1, {{state_nav, 4}}, {-1, 1}},
    {state_calls_write, 2, {{state_nav, 4}, {-2, 0}}, {-1, 0}},
    {state_calls_broadcast, 3, {{-1, 47}, {-2, 0}, {-1, 17}}, {-1, 1}},
    {state_calls_dirty, 1, {{state_nav, 4}}, {-1, 1}},
    {state_calls_write, 2, {{state_nav, 4}, {-2, 0}}, {-1, 0}},
    {state_calls_dirty, 1, {{state_nav, 4}}, {-1, 1}},
    {state_calls_write, 2, {{state_nav, 4}, {-2, 0}}, {-1, 0}},
    {state_calls_dirty, 1, {{state_nav, 4}}, {-1, 1}},
    {state_calls_write, 2, {{state_nav, 4}, {-2, 0}}, {-1, 0}},
    {state_calls_dirty, 1, {{state_nav, 4}}, {-1, 1}},
    {state_calls_write, 2, {{state_nav, 4}, {-2, 0}}, {-1, 0}},
    {state_calls_dirty, 1, {{state_nav, 4}}, {-1, 1}},
    {state_calls_write, 2, {{state_nav, 4}, {-2, 0}}, {-1, 0}},
    {state_calls_dirty, 1, {{state_nav, 4}}, {-1, 1}},
    {state_calls_write, 2, {{state_nav, 4}, {-2, 0}}, {-1, 0}},
    {state_calls_dirty, 1, {{state_nav, 4}}, {-1, 1}},
    {state_calls_write, 2, {{state_nav, 4}, {-2, 0}}, {-1, 0}},
    {state_calls_dirty, 1, {{state_nav, 4}}, {-1, 1}},
    {state_calls_write, 2, {{state_nav, 4}, {-2, 0}}, {-1, 0}},
    {state_calls_dirty, 1, {{state_nav, 4}}, {-1, 1}},
    {state_calls_write, 2, {{state_nav, 4}, {-2, 0}}, {-1, 0}},
    {state_calls_dirty, 1, {{state_nav, 4}}, {-1, 1}},
    {state_calls_write, 2, {{state_nav, 4}, {-2, 0}}, {-1, 0}},
    {state_calls_dirty, 1, {{state_nav, 4}}, {-1, 1}},
    {state_calls_write, 2, {{state_nav, 4}, {-2, 0}}, {-1, 0}},
    {state_calls_dirty, 1, {{state_nav, 4}}, {-1, 1}},
    {state_calls_write, 2, {{state_nav, 4}, {-2, 0}}, {-1, 0}},
    {state_calls_dirty, 1, {{state_nav, 4}}, {-1, 1}},
    {state_calls_write, 2, {{state_nav, 4}, {-2, 0}}, {-1, 0}},
    {state_calls_dirty, 1, {{state_nav, 4}}, {-1, 1}},
    {state_calls_write, 2, {{state_nav, 4}, {-2, 0}}, {-1, 0}},
    {state_calls_dirty, 1, {{state_nav, 4}}, {-1, 1}},
    {state_calls_write, 2, {{state_nav, 4}, {-2, 0}}, {-1, 0}},
    {state_calls_broadcast, 3, {{-1, 47}, {-2, 0}, {-1, 102}}, {-1, 1}},
    {state_calls_dirty, 1, {{state_nav, 4}}, {-1, 1}},
    {state_calls_write, 2, {{state_nav, 4}, {-2, 0}}, {-1, 0}},
    {state_calls_dirty, 1, {{state_nav, 4}}, {-1, 1}},
    {state_calls_write, 2, {{state_nav, 4}, {-2, 0}}, {-1, 0}},
    {state_calls_dirty, 1, {{state_nav, 4}}, {-1, 1}},
    {state_calls_write, 2, {{state_nav, 4}, {-2, 0}}, {-1, 0}},
    {state_calls_dirty, 1, {{state_nav, 4}}, {-1, 1}},
    {state_calls_write, 2, {{state_nav, 4}, {-2, 0}}, {-1, 0}},
    {state_calls_dirty, 1, {{state_nav, 4}}, {-1, 1}},
    {state_calls_write, 2, {{state_nav, 4}, {-2, 0}}, {-1, 0}},
    {state_calls_dirty, 1, {{state_nav, 4}}, {-1, 1}},
    {state_calls_write, 2, {{state_nav, 4}, {-2, 0}}, {-1, 0}},
    {state_calls_dirty, 1, {{state_nav, 4}}, {-1, 1}},
    {state_calls_write, 2, {{state_nav, 4}, {-2, 0}}, {-1, 0}},
    {state_calls_dirty, 1, {{state_nav, 4}}, {-1, 1}},
    {state_calls_write, 2, {{state_nav, 4}, {-2, 0}}, {-1, 0}},
    {state_calls_dirty, 1, {{state_nav, 4}}, {-1, 1}},
    {state_calls_write, 2, {{state_nav, 4}, {-2, 0}}, {-1, 0}},
    {state_calls_dirty, 1, {{state_nav, 4}}, {-1, 1}},
    {state_calls_write, 2, {{state_nav, 4}, {-2, 0}}, {-1, 0}},
    {state_calls_dirty, 1, {{state_nav, 4}}, {-1, 1}},
    {state_calls_write, 2, {{state_nav, 4}, {-2, 0}}, {-1, 0}},
    {state_calls_dirty, 1, {{state_nav, 4}}, {-1, 1}},
    {state_calls_write, 2, {{state_nav, 4}, {-2, 0}}, {-1, 0}},
    {state_calls_dirty, 1, {{state_nav, 4}}, {-1, 1}},
    {state_calls_write, 2, {{state_nav, 4}, {-2, 0}}, {-1, 0}},
    {state_calls_dirty, 1, {{state_nav, 4}}, {-1, 1}},
    {state_calls_write, 2, {{state_nav, 4}, {-2, 0}}, {-1, 0}},
    {state_calls_dirty, 1, {{state_nav, 4}}, {-1, 1}},
    {state_calls_write, 2, {{state_nav, 4}, {-2, 0}}, {-1, 0}},
    {state_calls_dirty, 1, {{state_nav, 4}}, {-1, 1}},
    {state_calls_write, 2, {{state_nav, 4}, {-2, 0}}, {-1, 0}},
    {state_calls_dirty, 1, {{state_nav, 4}}, {-1, 1}},
    {state_calls_write, 2, {{state_nav, 4}, {-2, 0}}, {-1, 0}},
    {state_calls_dirty, 1, {{state_nav, 4}}, {-1, 1}},
    {state_calls_write, 2, {{state_nav, 4}, {-2, 0}}, {-1, 0}},
    {state_calls_dirty, 1, {{state_nav, 4}}, {-1, 1}},
    {state_calls_write, 2, {{state_nav, 4}, {-2, 0}}, {-1, 0}},
    {state_calls_dirty, 1, {{state_nav, 4}}, {-1, 1}},
    {state_calls_write, 2, {{state_nav, 4}, {-2, 0}}, {-1, 0}},
    {state_calls_dirty, 1, {{state_nav, 4}}, {-1, 1}},
    {state_calls_write, 2, {{state_nav, 4}, {-2, 0}}, {-1, 0}},
    {state_calls_dirty, 1, {{state_nav, 4}}, {-1, 1}},
    {state_calls_write, 2, {{state_nav, 4}, {-2, 0}}, {-1, 0}},
    {state_calls_dirty, 1, {{state_nav, 4}}, {-1, 1}},
    {state_calls_write, 2, {{state_nav, 4}, {-2, 0}}, {-1, 0}},
    {state_calls_dirty, 1, {{state_nav, 4}}, {-1, 1}},
    {state_calls_write, 2, {{state_nav, 4}, {-2, 0}}, {-1, 0}},
    {state_calls_dirty, 1, {{state_nav, 4}}, {-1, 1}},
    {state_calls_write, 2, {{state_nav, 4}, {-2, 0}}, {-1, 0}},
    {state_calls_dirty, 1, {{state_nav, 4}}, {-1, 1}},
    {state_calls_write, 2, {{state_nav, 4}, {-2, 0}}, {-1, 0}},
    {state_calls_dirty, 1, {{state_nav, 4}}, {-1, 1}},
    {state_calls_write, 2, {{state_nav, 4}, {-2, 0}}, {-1, 0}},
    {state_calls_dirty, 1, {{state_nav, 4}}, {-1, 1}},
    {state_calls_write, 2, {{state_nav, 4}, {-2, 0}}, {-1, 0}},
    {state_calls_dirty, 1, {{state_nav, 4}}, {-1, 1}},
    {state_calls_write, 2, {{state_nav, 4}, {-2, 0}}, {-1, 0}},
    {state_calls_broadcast, 3, {{-1, 47}, {-2, 0}, {-1, 101}}, {-1, 1}},
    {state_calls_broadcast, 3, {{-1, 47}, {-2, 0}, {-1, 11}}, {-1, 1}},
    {state_calls_broadcast, 3, {{-1, 47}, {-2, 0}, {-1, 11}}, {-1, 1}},
};
// End of reference cases zsjmhtqttg.

const std::vector<uint8_t> state_packets[] = {
    {0x2c, 0x0b, 0x00, 0x00, 0x01, 0x00, 0x00, 0xff, 0xff, 0x00, 0x00},
    {0x2c, 0x0e, 0x00, 0x05, 0x00, 0x00, 0x00, 0xff, 0xff, 0x2a, 0xff, 0xff, 0x47, 0x01},
    {0x2c, 0x0b, 0x00, 0x02, 0x00, 0x00, 0x00, 0xff, 0xff, 0x47, 0x02},
    {0x2c,
     0x11,
     0x00,
     0x03,
     0x00,
     0x00,
     0x00,
     0x04,
     0x00,
     0x47,
     0xfe,
     0xff,
     0x55,
     0xfc,
     0xff,
     0xab,
     0x08},
    {0x2c,
     0x11,
     0x00,
     0x03,
     0x00,
     0x00,
     0x00,
     0xff,
     0xff,
     0x2a,
     0x08,
     0x00,
     0x8e,
     0xfc,
     0xff,
     0xab,
     0x08},
    {0x2c,
     0x11,
     0x00,
     0x00,
     0x00,
     0x00,
     0x00,
     0x04,
     0x00,
     0x47,
     0xff,
     0xff,
     0x2a,
     0xff,
     0xff,
     0x2a,
     0x01},
    {0x2c, 0x66, 0x00, 0x03, 0x00, 0x00, 0x00, 0xff, 0xff, 0x2a, 0x00, 0x00, 0x00, 0x02, 0x80,
     0x23, 0x00, 0x00, 0xc0, 0xff, 0xbf, 0x0a, 0x00, 0x00, 0x80, 0x00, 0xe0, 0x08, 0x00, 0x00,
     0xf0, 0xff, 0xaf, 0x02, 0x00, 0x00, 0x20, 0x00, 0x38, 0x02, 0x00, 0x00, 0xfc, 0xff, 0xab,
     0x00, 0x00, 0x00, 0x08, 0x00, 0x8e, 0x00, 0x00, 0x00, 0xff, 0xff, 0x2a, 0x00, 0x00, 0x00,
     0x02, 0x80, 0x23, 0x00, 0x00, 0xc0, 0xff, 0xbf, 0x0a, 0x00, 0x00, 0x80, 0x00, 0xe0, 0x08,
     0x00, 0x00, 0xf0, 0xff, 0xaf, 0x02, 0x00, 0x00, 0x20, 0x00, 0x38, 0x02, 0x00, 0x00, 0xfc,
     0xff, 0xab, 0x00, 0x00, 0x00, 0xfe, 0xff, 0x55, 0x00, 0x00, 0x00, 0x01},
    {0x2c, 0x65, 0x00, 0x03, 0x00, 0x00, 0x00, 0xff, 0xff, 0x2a, 0x08, 0x00, 0x8e, 0xfc, 0xff,
     0xab, 0x20, 0x00, 0x38, 0xf2, 0xff, 0xaf, 0x82, 0x00, 0xe0, 0xc8, 0xff, 0xbf, 0x0a, 0x02,
     0x80, 0x23, 0xff, 0xff, 0x2a, 0x08, 0x00, 0x8e, 0xfc, 0xff, 0xab, 0x20, 0x00, 0x38, 0xf2,
     0xff, 0xaf, 0x82, 0x00, 0xe0, 0xc8, 0xff, 0xbf, 0x0a, 0x02, 0x80, 0x23, 0xff, 0xff, 0x2a,
     0x08, 0x00, 0x8e, 0xfc, 0xff, 0xab, 0x20, 0x00, 0x38, 0xf2, 0xff, 0xaf, 0x82, 0x00, 0xe0,
     0xc8, 0xff, 0xbf, 0x0a, 0x02, 0x80, 0x23, 0xff, 0xff, 0x2a, 0x08, 0x00, 0x8e, 0xfc, 0xff,
     0xab, 0x20, 0x00, 0x38, 0xf2, 0xff, 0xaf, 0xe2, 0xff, 0x5f, 0x45},
    {0x2c, 0x0b, 0x00, 0x05, 0x00, 0x00, 0x00, 0xff, 0xff, 0x47, 0x01},
    {0x2c, 0x0b, 0x00, 0x05, 0x00, 0x00, 0x00, 0xff, 0xff, 0x47, 0x01},
};
constexpr UnitName catalogue_keys[] = {
    {"Axe"}, {"Blue"}, {"Cold"}, {"d"}, {"ee"}, {"f"}, {"G"}, {"H"}, {"last"}
};

struct Fixture {
    std::unique_ptr<KingdomsGame> game = std::make_unique<KingdomsGame>();
    RecordSession session{*game};
    sim::core::units::MissionHeader mission{};
    KingdomsNetPlayerSetup setup[11]{};
    UnitName storage[10][10]{};
    UnitNameExchange exchange{session, mission, std::span(setup).first<10>()};
    std::vector<uint8_t> packet{};
    uint32_t sender{}, target{}, sends{}, result{1}, filters{}, waits{};
    KingdomsUnitListSlot* filtered{};
    const StateCall* calls{};
    uint32_t remaining{};

    Fixture() {
        for (size_t i = 0; i < 10; ++i)
            exchange.storage[i] = storage[i];
        session.hooks.context = this;
        session.queued = true;
        game->send_enable = 1;
        session.hooks.directed =
            [](void* context, uint32_t from, uint32_t to, std::span<const uint8_t> bytes) {
                auto& f = *static_cast<Fixture*>(context);
                f.target = to;
                return f.capture(from, bytes);
            };
        session.hooks.enqueue = [](void* context, uint32_t from, std::span<const uint8_t> bytes) {
            auto& f = *static_cast<Fixture*>(context);
            if (f.calls) {
                const auto& call = f.next(state_calls_broadcast);
                OA_CHECK(from == call.arguments[0].offset);
                OA_CHECK(call.arguments[1].buffer == -2);
                OA_CHECK(bytes.size() == static_cast<size_t>(call.arguments[2].offset));
            }
            return f.capture(from, bytes);
        };
        exchange.hooks.context = this;
        exchange.hooks.filter = [](void* context, UnitNameList list) {
            auto& f = *static_cast<Fixture*>(context);
            ++f.filters;
            f.filtered = &list.slots;
            OA_CHECK(list.storage.data() == f.storage[f.exchange.list.local_seat]);
            OA_CHECK(list.slots.names_begin == 0 && list.slots.names_end == 0);
        };
        exchange.hooks.wait = [](void* context, uint32_t ms) {
            auto& f = *static_cast<Fixture*>(context);
            OA_CHECK(ms == 200);
            ++f.waits;
            f.exchange.list.finished[9] = 1;
        };
    }

    uint32_t capture(uint32_t from, std::span<const uint8_t> bytes) {
        ++sends;
        sender = from;
        packet.assign(bytes.begin(), bytes.end());
        return result;
    }

    const StateCall& next(StateCalled kind) {
        OA_CHECK(remaining != 0);
        if (!remaining)
            return state_calls[0];
        --remaining;
        OA_CHECK(calls->called == kind);
        return *calls++;
    }

    template <class Case>
    void seed_names(const Case& c) {
        auto& list = exchange.list;
        list.local_seat = c.exchange_local;
        list.local_id = c.exchange_sender;
        list.zero = c.exchange_cursor;
        list.finished[0] = c.exchange_done;
        list.finished[9] = c.exchange_last;
        list.checksum_ack[9] = c.exchange_ack;
        if (c.exchange_start.buffer >= 0) {
            const auto count = static_cast<uint32_t>(c.exchange_finish.offset / 4);
            std::copy_n(catalogue_keys, count, storage[0]);
            list.names[0].names_begin = 1;
            list.names[0].names_end = count + 1;
            list.names[0].names_capacity = 11;
        }
    }

    template <class Case>
    void prepare(const Case& c) {
        seed_names(c);
        mission.kind = c.mission_kind;
        auto& local = game->players[0];
        local.directplay_id = c.game_id0;
        local.occupied = c.game_used0;
        local.status = c.game_status0;
        auto& remote = game->players[9];
        remote.directplay_id = c.game_id9;
        remote.occupied = c.game_used9;
        remote.status = c.game_status9;
        setup[0].role = c.info_role;
        setup[9].role = c.info_role;
        auto& spare = game->players[10];
        spare.directplay_id = c.game_id10;
        spare.occupied = c.game_used10;
        spare.status = c.game_status10;
        setup[10].role = c.info_role;
    }

    template <class Ref>
    void check_pending(const char* player, Ref expected) {
        if (expected.buffer < 0)
            OA_CHECK(player == nullptr);
        else
            OA_CHECK(player == reinterpret_cast<const char*>(game.get()) + expected.offset);
    }

    template <class Case, class Change>
    void check_list(KingdomsUnitList expected, const Case& c, const Change* changes) {
        for (uint32_t i = 0; i < c.change_count; ++i) {
            const auto& change = changes[c.first_change + i];
            OA_CHECK(change.buffer == 0);
            // The leading byte of each string store is private to its allocator.
            if (change.offset < offsetof(KingdomsUnitList, finished) &&
                change.offset % sizeof(KingdomsUnitListSlot) == 0)
                continue;
            reinterpret_cast<uint8_t*>(&expected)[change.offset] = change.value;
        }
        OA_CHECK(std::memcmp(&expected, &exchange.list, sizeof expected) == 0);
    }
};

void test_lifetime() {
    for (const auto& c : initial_cases) {
        Fixture f;
        f.prepare(c);
        const auto before = f.exchange.list;
        net_init_unit_names(f.exchange);
        f.check_list(before, c, initial_changes);
        OA_CHECK(f.filters == c.call_count);
        OA_CHECK(
            f.filtered ==
            &f.exchange.list.names[initial_calls[c.first_call].arguments[0].offset / 16]
        );
    }
    for (const auto& c : start_cases) {
        Fixture f;
        f.prepare(c);
        f.exchange.active = c.active.buffer >= 0;
        const auto before = f.exchange.list;
        net_start_unit_names(f.exchange);
        OA_CHECK(f.exchange.active);
        f.check_list(before, c, start_changes);
        OA_CHECK(f.filters == (c.call_count ? 1u : 0u));
        if (c.call_count) {
            OA_CHECK(sizeof(KingdomsUnitList) == start_calls[c.first_call].arguments[0].offset);
            OA_CHECK(
                f.filtered ==
                &f.exchange.list.names[start_calls[c.first_call + 1].arguments[0].offset / 16]
            );
        }
    }
    for (const auto& c : stop_cases) {
        Fixture f;
        f.exchange.active = c.active.buffer >= 0;
        if (f.exchange.active) {
            f.exchange.list.names[9].names_end = 7;
            OA_CHECK(stop_calls[c.first_call].called == stop_calls_destroy);
            OA_CHECK(stop_calls[c.first_call + 1].called == stop_calls_release);
        }
        net_stop_unit_names(f.exchange);
        OA_CHECK(!f.exchange.active && f.exchange.list.names[9].names_end == 0);
    }
}

void test_waiting() {
    for (const auto& c : pending_cases) {
        Fixture f;
        f.prepare(c);
        f.check_pending(net_pending_unit_name_player(f.exchange), c.result);
    }
    for (const auto& c : ready_cases) {
        Fixture f;
        f.prepare(c);
        OA_CHECK(static_cast<uint8_t>(net_unit_names_ready(f.exchange)) == c.result);
    }
    for (const auto& c : waiting_cases) {
        Fixture f;
        f.prepare(c);
        f.exchange.active = c.active.buffer >= 0;
        f.check_pending(net_waiting_unit_name_player(f.exchange), c.result);
    }
}

void test_send_names() {
    for (const auto& c : checksum_cases) {
        Fixture f;
        f.seed_names(c);
        OA_CHECK(net_checksum_unit_names(f.exchange, c.seat) == c.result);
    }
    size_t index = 0;
    for (const auto& c : send_names_cases) {
        Fixture f;
        f.prepare(c);
        const auto before = f.exchange.list;
        if (c.call_count)
            f.result = static_cast<uint32_t>(send_names_calls[c.first_call].result.offset);
        net_send_unit_name_list(f.exchange);
        f.check_list(before, c, send_names_changes);
        OA_CHECK(f.sends == c.call_count);
        OA_CHECK(f.packet == send_names_packets[index++]);
        if (c.call_count) {
            const auto& call = send_names_calls[c.first_call];
            OA_CHECK(f.sender == call.arguments[0].offset);
            OA_CHECK(
                f.target == (call.called == send_names_calls_direct ? call.arguments[1].offset : 0)
            );
            OA_CHECK(
                f.packet.size() ==
                static_cast<size_t>(call.arguments[call.argument_count - 1].offset)
            );
        }
    }
}

void test_receive_names() {
    for (const auto& c : receive_cases) {
        Fixture f;
        f.seed_names(c);
        const auto before = f.exchange.list;
        const std::array<uint8_t, 4> data{
            static_cast<uint8_t>(c.payload_hash),
            static_cast<uint8_t>(c.payload_hash >> 8),
            static_cast<uint8_t>(c.payload_hash >> 16),
            static_cast<uint8_t>(c.payload_hash >> 24)
        };
        OA_CHECK(net_handle_unit_name_list(f.exchange, c.seat, std::span(data).first(c.length)));
        f.check_list(before, c, receive_changes);
        OA_CHECK(f.sends == 0);
    }
    for (const auto& c : accept_names_cases) {
        Fixture f;
        f.prepare(c);
        f.exchange.active = c.active.buffer >= 0;
        const auto before = f.exchange.list;
        const uint8_t data[] = {
            static_cast<uint8_t>(c.payload_hash),
            static_cast<uint8_t>(c.payload_hash >> 8),
            0,
            0,
            0,
            0,
            0
        };
        OA_CHECK(net_accept_unit_name_list(
            f.exchange, std::span(data).first(data[1]), static_cast<uint8_t>(c.seat)
        ));
        OA_CHECK(f.exchange.active);
        f.check_list(before, c, accept_names_changes);
        OA_CHECK(f.filters == (c.call_count ? 1u : 0u));
        if (c.call_count) {
            OA_CHECK(
                accept_names_calls[c.first_call].arguments[0].offset == sizeof(KingdomsUnitList)
            );
            OA_CHECK(
                f.filtered ==
                &f.exchange.list
                     .names[accept_names_calls[c.first_call + 1].arguments[0].offset / 16]
            );
        }
    }
    for (const auto& c : tokens_cases) {
        Fixture f;
        f.prepare(c);
        constexpr uint8_t data[] = " Axe\tBLUE\r\naxe";
        OA_CHECK(sizeof data == c.length);
        auto& list = f.exchange.list.names[c.seat];
        list.names_begin = 1;
        list.names_end = 1;
        list.names_capacity = 8;
        OA_CHECK(net_handle_unit_name_list(f.exchange, static_cast<uint8_t>(c.seat), data));
        OA_CHECK(list.names_end - list.names_begin == tokens_changes[c.first_change].value / 4u);
        OA_CHECK(std::string_view(f.storage[9][0].text) == "Axe");
        OA_CHECK(std::string_view(f.storage[9][1].text) == "BLUE");
        const auto& send = tokens_calls[c.first_call + c.call_count - 1];
        OA_CHECK(send.called == tokens_calls_direct && f.sends == 1);
        OA_CHECK(f.sender == send.arguments[0].offset && f.target == send.arguments[1].offset);
        OA_CHECK(f.packet == tokens_packets[0]);
    }
}

void test_common() {
    for (const auto& c : common_cases) {
        Fixture f;
        f.prepare(c);
        f.storage[9][0] = {"bLuE"};
        auto& slots = f.exchange.list.names[9];
        slots.names_begin = 1;
        slots.names_end = 2;
        slots.names_capacity = 11;
        UnitName output[4]{};
        KingdomsUnitListSlot result{};
        net_match_watcher_names(f.exchange, {output, result});
        const uint32_t count = common_changes[c.first_change].value / 4;
        OA_CHECK(result.names_end - result.names_begin == count);
        OA_CHECK(result.names_capacity == 5);
        OA_CHECK(std::string_view(output[0].text) == (count == 1 ? "Blue" : "Axe"));
        if (count == 2)
            OA_CHECK(std::string_view(output[1].text) == "Blue");
        OA_CHECK(f.waits == 0);
        f.exchange.list.finished[9] = 0;
        net_match_watcher_names(f.exchange, {output, result});
        OA_CHECK(f.waits == (c.info_role == 1 ? 1u : 0u));
        OA_CHECK(result.names_end - result.names_begin == count * 2);
    }
}

void test_invalid_records() {
    Fixture f;
    const uint8_t valid[] = {45, 3, 0};
    const uint8_t wrong[] = {44, 3, 0}, long_record[] = {45, 4, 0}, short_record[] = {45, 2, 0};
    for (size_t size = 0; size < 3; ++size)
        OA_CHECK(!net_accept_unit_name_list(f.exchange, std::span(valid).first(size), 9));
    OA_CHECK(!net_accept_unit_name_list(f.exchange, valid, 10));
    OA_CHECK(!net_accept_unit_name_list(f.exchange, wrong, 9));
    OA_CHECK(!net_accept_unit_name_list(f.exchange, long_record, 9));
    OA_CHECK(!net_accept_unit_name_list(f.exchange, short_record, 9));
    OA_CHECK(!f.exchange.active);
    OA_CHECK(!net_handle_unit_name_list(f.exchange, 10, {}));
    const uint8_t unterminated[] = {'a', 'b', 'c'};
    const uint8_t too_long[] = "valid 12345678901234567890123456789012";
    OA_CHECK(!net_handle_unit_name_list(f.exchange, 9, unterminated));
    OA_CHECK(!net_handle_unit_name_list(f.exchange, 9, too_long));
    OA_CHECK(!f.sends && !f.exchange.list.names[9].names_begin);
    const uint8_t longest[] = "1234567890123456789012345678901";
    OA_CHECK(net_handle_unit_name_list(f.exchange, 9, longest));
    OA_CHECK(std::string_view(f.storage[9][0].text) == "1234567890123456789012345678901");
}

#ifndef _WIN32
void test_full_catalogue() {
    Fixture f;
    f.exchange.storage[9] = std::span(f.storage[9]).first(1);
    constexpr uint8_t names[] = "Axe Blue";
    auto* log = std::tmpfile();
    OA_CHECK(log);
    if (!log)
        return;
    const auto pid = fork();
    if (pid == 0) {
        if (dup2(fileno(log), STDERR_FILENO) != -1)
            _exit(net_handle_unit_name_list(f.exchange, 9, names) ? 0 : 1);
        _exit(2);
    }
    OA_CHECK(pid > 0);
    if (pid > 0) {
        int status{};
        OA_CHECK(waitpid(pid, &status, 0) == pid);
        OA_CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
        std::rewind(log);
        char line[128]{};
        OA_CHECK(std::fgets(line, sizeof line, log) != nullptr);
        OA_CHECK(std::string_view(line) == "not implemented: unit name list full\n");
    }
    std::fclose(log);
}
#endif

void test_snapshot() {
    for (const auto& c : snapshot_cases) {
        Fixture f;
        f.game->type_id_bits = c.game_width;
        KingdomsUnit unit{};
        unit.type_index = c.unit_type;
        unit.flags = c.unit_flags;
        unit.pos_x = c.unit_x;
        unit.pos_y = c.unit_y;
        unit.pos_z = c.unit_z;
        unit.heading = c.unit_heading;
        unit.pitch = c.unit_pitch;
        unit.bank = c.unit_bank;
        unit.speed_limit = c.unit_speed;
        unit.attach_piece = c.unit_piece;
        unit.health = c.unit_health;
        unit.build_remaining = std::bit_cast<float>(c.unit_build);
        unit.experience = static_cast<int32_t>(c.unit_experience);
        unit.activity = c.unit_activity;
        unit.motion = c.unit_motion.buffer == snapshot_motion;
        unit.carrier = c.unit_carrier.buffer == snapshot_carrier;
        KingdomsUnitDef definition{};
        definition.max_velocity = c.definition_max;
        definition.experience = c.definition_step;
        KingdomsUnit carrier{};
        carrier.flags = c.carrier_flags;
        carrier.slot_index = c.carrier_slot;
        sim::movement::Motion motion{};
        motion.speed = c.motion_speed;
        motion.along = c.motion_along;
        motion.cross = c.motion_cross;
        motion.lateral = c.motion_lateral;
        motion.flags = c.motion_flags;
        sim::movement::UnitLinks links{};
        links.definition = &definition;
        links.motion = &motion;
        links.carrier = &carrier;
        UnitStateHooks hooks{};
        hooks.context = &unit;
        hooks.veteran_level = [](void* context, const KingdomsUnit& selected) {
            OA_CHECK(&selected == context && selected.experience == 731);
            return 7;
        };
        std::array<uint8_t, 128> actual{}, expected{};
        net::BitWriter writer{};
        net::bit_writer_attach(
            &writer, actual.data(), c.writer_capacity, c.writer_word, c.writer_bit
        );
        net_write_unit_full_state(
            writer, *f.game, c.p_unit.buffer == snapshot_unit ? &unit : nullptr, links, hooks
        );
        uint32_t word = c.writer_word, bit = c.writer_bit;
        for (uint32_t i = 0; i < c.change_count; ++i) {
            const auto& change = snapshot_changes[c.first_change + i];
            if (change.buffer == snapshot_packed)
                expected[change.offset] = change.value;
            else if (change.buffer == snapshot_writer && change.offset == 0)
                word = change.value;
            else if (change.buffer == snapshot_writer && change.offset == 4)
                bit = change.value;
            else
                OA_CHECK(false);
        }
        OA_CHECK(writer.error == net::WireError::ok);
        OA_CHECK(writer.word_index == word);
        OA_CHECK(writer.bit_position == bit);
        OA_CHECK(actual == expected);
    }
}

void test_state() {
    size_t index = 0;
    for (const auto& c : state_cases) {
        Fixture f;
        f.game->type_id_bits = c.game_width;
        f.game->sim_tick = c.game_tick;
        KingdomsMatchSettings settings{};
        settings.unit_modulus = c.settings_modulus;
        auto& player = f.game->players[c.player_index];
        player.index = c.player_index;
        player.directplay_id = c.player_id;
        player.status = 1;
        player.occupied = 1;
        player.body_tick = c.player_tick;
        player.units_begin = c.player_base;
        player.unit_limit = c.player_limit;
        auto expected = player;
        for (uint32_t i = 0; i < c.change_count; ++i) {
            const auto& change = state_changes[c.first_change + i];
            OA_CHECK(change.buffer == state_player);
            reinterpret_cast<uint8_t*>(&expected)[change.offset] = change.value;
        }
        KingdomsUnit units[4]{};
        units[3].flags = c.units_flags3;
        units[0].type_index = c.units_type0;
        units[0].slot_index = c.units_slot0;
        units[0].motion = c.units_motion0.buffer == state_nav;
        units[0].flags = c.units_flags0;
        units[2].type_index = c.units_type2;
        units[2].slot_index = c.units_slot2;
        units[2].motion = c.units_motion2.buffer == state_nav;
        units[2].flags = c.units_flags2;
        sim::movement::Motion motion{};
        motion.navigator = static_cast<uint32_t>(c.nav_self.offset);
        sim::movement::UnitLinks links[3]{};
        for (auto& link : links) {
            link.seat = &player;
            link.motion = &motion;
        }
        UnitStateCursors cursors{};
        cursors.next[c.player_index] = c.cursor;
        f.calls = state_calls + c.first_call;
        f.remaining = c.call_count;
        UnitStateHooks hooks{};
        hooks.context = &f;
        hooks.changed = [](void* context, oa_ref32 navigator) {
            const auto& call = static_cast<Fixture*>(context)->next(state_calls_dirty);
            OA_CHECK(
                call.arguments[0].buffer == state_nav && call.arguments[0].offset == navigator
            );
            return static_cast<uint32_t>(call.result.offset);
        };
        hooks.write_delta = [](void* context, oa_ref32 navigator, net::BitWriter& stream) {
            const auto& call = static_cast<Fixture*>(context)->next(state_calls_write);
            OA_CHECK(
                call.arguments[0].buffer == state_nav && call.arguments[0].offset == navigator
            );
            OA_CHECK(call.arguments[1].buffer == -2 && stream.storage != nullptr);
        };
        net_send_unit_state(f.session, cursors, player, settings, {units, units + 2}, links, hooks);
        OA_CHECK(f.remaining == 0 && f.sends == 1);
        OA_CHECK(cursors.next[c.player_index] == (c.cursor_written ? c.cursor_after : c.cursor));
        OA_CHECK(std::memcmp(&expected, &player, sizeof player) == 0);
        OA_CHECK(f.packet == state_packets[index++]);
    }
}
} // namespace

int main() {
    test_lifetime();
    test_waiting();
    test_send_names();
    test_receive_names();
    test_common();
    test_invalid_records();
#ifndef _WIN32
    test_full_catalogue();
#endif
    test_snapshot();
    test_state();
    return oa::test::check_exit_status();
}
