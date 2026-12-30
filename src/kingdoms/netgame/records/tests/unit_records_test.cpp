// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Unit catalogue negotiation and the rotating unit-state bit stream.
#include "oa/kingdoms/netgame/records.hpp"
#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstdint>
#include <cstring>
#include <memory>
#include <span>
#include <string_view>
#include <vector>

namespace {
using namespace oa::kingdoms;
using namespace oa::kingdoms::netgame::records;
namespace net = oa::netgame;

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/netgame/records/tests/cases/unit_records_test.txt"
};

enum InitialBuffer : int8_t { initial_exchange, initial_game, initial_mission, initial_info };

struct InitialCase {
    oa::test::Ref p_exchange{};
    uint32_t exchange_local{};
    uint32_t exchange_sender{};
    uint32_t exchange_cursor{};
    uint8_t exchange_done{};
    uint8_t exchange_ack{};
    uint8_t exchange_last{};
    oa::test::Ref exchange_start{};
    oa::test::Ref exchange_finish{};
    oa::test::Ref game_mission{};
    uint32_t game_used0{};
    uint32_t game_id0{};
    uint8_t game_status0{};
    oa::test::Ref game_info0{};
    uint32_t game_used9{};
    uint32_t game_id9{};
    uint8_t game_status9{};
    oa::test::Ref game_info9{};
    uint32_t game_used10{};
    uint32_t game_id10{};
    uint8_t game_status10{};
    oa::test::Ref game_info10{};
    int32_t mission_kind{};
    uint8_t info_role{};
    oa::test::Ref root{};
    oa::test::Ref result{};
    /// Index into initial_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into initial_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum InitialCalled : uint8_t { initial_calls_collect };

inline const auto& initial_cases = reference_file.cases<InitialCase, 2>("initial");
inline const auto& initial_changes = reference_file.changes<31>("initial");
inline const auto& initial_calls = reference_file.calls<InitialCalled, 1, 2>("initial");

enum StartBuffer : int8_t { start_exchange, start_game, start_mission, start_info };

struct StartCase {
    uint32_t exchange_local{};
    uint32_t exchange_sender{};
    uint32_t exchange_cursor{};
    uint8_t exchange_done{};
    uint8_t exchange_ack{};
    uint8_t exchange_last{};
    oa::test::Ref exchange_start{};
    oa::test::Ref exchange_finish{};
    oa::test::Ref game_mission{};
    uint32_t game_used0{};
    uint32_t game_id0{};
    uint8_t game_status0{};
    oa::test::Ref game_info0{};
    uint32_t game_used9{};
    uint32_t game_id9{};
    uint8_t game_status9{};
    oa::test::Ref game_info9{};
    uint32_t game_used10{};
    uint32_t game_id10{};
    uint8_t game_status10{};
    oa::test::Ref game_info10{};
    int32_t mission_kind{};
    uint8_t info_role{};
    oa::test::Ref root{};
    oa::test::Ref active{};
    /// Index into start_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into start_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum StartCalled : uint8_t { start_calls_allocate, start_calls_collect };

inline const auto& start_cases = reference_file.cases<StartCase, 2>("start");
inline const auto& start_changes = reference_file.changes<13>("start");
inline const auto& start_calls = reference_file.calls<StartCalled, 1, 2>("start");

enum PendingBuffer : int8_t { pending_exchange, pending_game, pending_mission, pending_info };

struct PendingCase {
    oa::test::Ref p_exchange{};
    uint32_t exchange_local{};
    uint32_t exchange_sender{};
    uint32_t exchange_cursor{};
    uint8_t exchange_done{};
    uint8_t exchange_ack{};
    uint8_t exchange_last{};
    oa::test::Ref exchange_start{};
    oa::test::Ref exchange_finish{};
    oa::test::Ref game_mission{};
    uint32_t game_used0{};
    uint32_t game_id0{};
    uint8_t game_status0{};
    oa::test::Ref game_info0{};
    uint32_t game_used9{};
    uint32_t game_id9{};
    uint8_t game_status9{};
    oa::test::Ref game_info9{};
    uint32_t game_used10{};
    uint32_t game_id10{};
    uint8_t game_status10{};
    oa::test::Ref game_info10{};
    int32_t mission_kind{};
    uint8_t info_role{};
    oa::test::Ref root{};
    oa::test::Ref result{};
};

inline const auto& pending_cases = reference_file.cases<PendingCase, 8>("pending");

enum ReadyBuffer : int8_t { ready_exchange, ready_game, ready_mission, ready_info };

struct ReadyCase {
    oa::test::Ref p_exchange{};
    uint32_t exchange_local{};
    uint32_t exchange_sender{};
    uint32_t exchange_cursor{};
    uint8_t exchange_done{};
    uint8_t exchange_ack{};
    uint8_t exchange_last{};
    oa::test::Ref exchange_start{};
    oa::test::Ref exchange_finish{};
    oa::test::Ref game_mission{};
    uint32_t game_used0{};
    uint32_t game_id0{};
    uint8_t game_status0{};
    oa::test::Ref game_info0{};
    uint32_t game_used9{};
    uint32_t game_id9{};
    uint8_t game_status9{};
    oa::test::Ref game_info9{};
    uint32_t game_used10{};
    uint32_t game_id10{};
    uint8_t game_status10{};
    oa::test::Ref game_info10{};
    int32_t mission_kind{};
    uint8_t info_role{};
    oa::test::Ref root{};
    uint8_t result{};
};

inline const auto& ready_cases = reference_file.cases<ReadyCase, 3>("ready");

enum WaitingBuffer : int8_t { waiting_exchange, waiting_game, waiting_mission, waiting_info };

struct WaitingCase {
    uint32_t exchange_local{};
    uint32_t exchange_sender{};
    uint32_t exchange_cursor{};
    uint8_t exchange_done{};
    uint8_t exchange_ack{};
    uint8_t exchange_last{};
    oa::test::Ref exchange_start{};
    oa::test::Ref exchange_finish{};
    oa::test::Ref game_mission{};
    uint32_t game_used0{};
    uint32_t game_id0{};
    uint8_t game_status0{};
    oa::test::Ref game_info0{};
    uint32_t game_used9{};
    uint32_t game_id9{};
    uint8_t game_status9{};
    oa::test::Ref game_info9{};
    uint32_t game_used10{};
    uint32_t game_id10{};
    uint8_t game_status10{};
    oa::test::Ref game_info10{};
    int32_t mission_kind{};
    uint8_t info_role{};
    oa::test::Ref root{};
    oa::test::Ref active{};
    oa::test::Ref result{};
};

inline const auto& waiting_cases = reference_file.cases<WaitingCase, 4>("waiting");

enum ChecksumBuffer : int8_t { checksum_exchange, checksum_names, checksum_text };

struct ChecksumCase {
    oa::test::Ref p_exchange{};
    uint8_t seat{};
    uint32_t exchange_local{};
    uint32_t exchange_sender{};
    uint32_t exchange_cursor{};
    uint8_t exchange_done{};
    uint8_t exchange_ack{};
    uint8_t exchange_last{};
    oa::test::Ref exchange_start{};
    oa::test::Ref exchange_finish{};
    uint32_t result{};
};

inline const auto& checksum_cases = reference_file.cases<ChecksumCase, 6>("checksum");

enum SendNamesBuffer : int8_t {
    send_names_exchange,
    send_names_names,
    send_names_text,
    send_names_game,
    send_names_mission,
    send_names_info
};

struct SendNamesCase {
    oa::test::Ref p_exchange{};
    uint32_t exchange_local{};
    uint32_t exchange_sender{};
    uint32_t exchange_cursor{};
    uint8_t exchange_done{};
    uint8_t exchange_ack{};
    uint8_t exchange_last{};
    oa::test::Ref exchange_start{};
    oa::test::Ref exchange_finish{};
    oa::test::Ref game_mission{};
    uint32_t game_used0{};
    uint32_t game_id0{};
    uint8_t game_status0{};
    oa::test::Ref game_info0{};
    uint32_t game_used9{};
    uint32_t game_id9{};
    uint8_t game_status9{};
    oa::test::Ref game_info9{};
    uint32_t game_used10{};
    uint32_t game_id10{};
    uint8_t game_status10{};
    oa::test::Ref game_info10{};
    int32_t mission_kind{};
    uint8_t info_role{};
    oa::test::Ref root{};
    /// Index into send_names_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into send_names_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SendNamesCalled : uint8_t { send_names_calls_direct, send_names_calls_broadcast };

inline const auto& send_names_cases = reference_file.cases<SendNamesCase, 8>("send_names");
inline const auto& send_names_changes = reference_file.changes<4>("send_names");
inline const auto& send_names_calls = reference_file.calls<SendNamesCalled, 4, 6>("send_names");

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

enum ReceiveBuffer : int8_t { receive_exchange, receive_payload, receive_names, receive_text };

struct ReceiveCase {
    oa::test::Ref p_exchange{};
    uint8_t seat{};
    oa::test::Ref p_payload{};
    uint32_t length{};
    uint32_t exchange_local{};
    uint32_t exchange_sender{};
    uint32_t exchange_cursor{};
    uint8_t exchange_done{};
    uint8_t exchange_ack{};
    uint8_t exchange_last{};
    oa::test::Ref exchange_start{};
    oa::test::Ref exchange_finish{};
    uint32_t payload_hash{};
    /// Index into receive_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& receive_cases = reference_file.cases<ReceiveCase, 6>("receive");
inline const auto& receive_changes = reference_file.changes<3>("receive");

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

struct TokensCase {
    oa::test::Ref p_exchange{};
    uint32_t seat{};
    oa::test::Ref p_payload{};
    uint32_t length{};
    uint32_t exchange_local{};
    uint32_t exchange_sender{};
    uint32_t exchange_cursor{};
    uint8_t exchange_done{};
    uint8_t exchange_ack{};
    uint8_t exchange_last{};
    oa::test::Ref exchange_start{};
    oa::test::Ref exchange_finish{};
    oa::test::Ref exchange_remote{};
    oa::test::Ref exchange_remote_end{};
    oa::test::Ref exchange_capacity{};
    oa::test::Ref game_mission{};
    uint32_t game_used0{};
    uint32_t game_id0{};
    uint8_t game_status0{};
    oa::test::Ref game_info0{};
    uint32_t game_used9{};
    uint32_t game_id9{};
    uint8_t game_status9{};
    oa::test::Ref game_info9{};
    uint32_t game_used10{};
    uint32_t game_id10{};
    uint8_t game_status10{};
    oa::test::Ref game_info10{};
    int32_t mission_kind{};
    uint8_t info_role{};
    oa::test::Ref root{};
    /// Index into tokens_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into tokens_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum TokensCalled : uint8_t {
    tokens_calls_duplicate,
    tokens_calls_thread,
    tokens_calls_allocate,
    tokens_calls_free,
    tokens_calls_direct
};

inline const auto& tokens_cases = reference_file.cases<TokensCase, 1>("tokens");
inline const auto& tokens_changes = reference_file.changes<1>("tokens");
inline const auto& tokens_calls = reference_file.calls<TokensCalled, 4, 9>("tokens");

const std::vector<uint8_t> tokens_packets[] = {
    {0x2d, 0x07, 0x00, 0x02, 0x00, 0x3b, 0x0d},
};

enum AcceptNamesBuffer : int8_t {
    accept_names_exchange,
    accept_names_payload,
    accept_names_game,
    accept_names_mission,
    accept_names_info
};

struct AcceptNamesCase {
    oa::test::Ref p_payload{};
    uint32_t seat{};
    uint32_t exchange_local{};
    uint32_t exchange_sender{};
    uint32_t exchange_cursor{};
    uint8_t exchange_done{};
    uint8_t exchange_ack{};
    uint8_t exchange_last{};
    oa::test::Ref exchange_start{};
    oa::test::Ref exchange_finish{};
    uint32_t payload_hash{};
    oa::test::Ref game_mission{};
    uint32_t game_used0{};
    uint32_t game_id0{};
    uint8_t game_status0{};
    oa::test::Ref game_info0{};
    uint32_t game_used9{};
    uint32_t game_id9{};
    uint8_t game_status9{};
    oa::test::Ref game_info9{};
    uint32_t game_used10{};
    uint32_t game_id10{};
    uint8_t game_status10{};
    oa::test::Ref game_info10{};
    int32_t mission_kind{};
    uint8_t info_role{};
    oa::test::Ref root{};
    oa::test::Ref active{};
    /// Index into accept_names_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into accept_names_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum AcceptNamesCalled : uint8_t { accept_names_calls_allocate, accept_names_calls_collect };

inline const auto& accept_names_cases = reference_file.cases<AcceptNamesCase, 3>("accept_names");
inline const auto& accept_names_changes = reference_file.changes<16>("accept_names");
inline const auto& accept_names_calls =
    reference_file.calls<AcceptNamesCalled, 1, 2>("accept_names");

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

struct CommonCase {
    oa::test::Ref p_exchange{};
    oa::test::Ref p_out{};
    uint32_t exchange_local{};
    uint32_t exchange_sender{};
    uint32_t exchange_cursor{};
    uint8_t exchange_done{};
    uint8_t exchange_ack{};
    uint8_t exchange_last{};
    oa::test::Ref exchange_start{};
    oa::test::Ref exchange_finish{};
    oa::test::Ref exchange_remote{};
    oa::test::Ref exchange_remote_end{};
    oa::test::Ref exchange_capacity{};
    oa::test::Ref out_start{};
    oa::test::Ref out_finish{};
    oa::test::Ref out_limit{};
    oa::test::Ref game_mission{};
    uint32_t game_used0{};
    uint32_t game_id0{};
    uint8_t game_status0{};
    oa::test::Ref game_info0{};
    uint32_t game_used9{};
    uint32_t game_id9{};
    uint8_t game_status9{};
    oa::test::Ref game_info9{};
    uint32_t game_used10{};
    uint32_t game_id10{};
    uint8_t game_status10{};
    oa::test::Ref game_info10{};
    int32_t mission_kind{};
    uint8_t info_role{};
    oa::test::Ref root{};
    /// Index into common_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& common_cases = reference_file.cases<CommonCase, 2>("common");
inline const auto& common_changes = reference_file.changes<2>("common");

enum SnapshotBuffer : int8_t {
    snapshot_writer,
    snapshot_packed,
    snapshot_unit,
    snapshot_definition,
    snapshot_motion,
    snapshot_carrier,
    snapshot_game
};

struct SnapshotCase {
    oa::test::Ref p_writer{};
    oa::test::Ref p_unit{};
    uint32_t writer_word{};
    uint32_t writer_bit{};
    uint32_t writer_capacity{};
    oa::test::Ref writer_data{};
    uint16_t unit_type{};
    oa::test::Ref unit_motion{};
    int32_t unit_x{};
    int32_t unit_y{};
    int32_t unit_z{};
    uint16_t unit_bank{};
    uint16_t unit_heading{};
    uint16_t unit_pitch{};
    oa::test::Ref unit_carrier{};
    oa::test::Ref unit_definition{};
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
    oa::test::Ref root{};
    /// Index into snapshot_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& snapshot_cases = reference_file.cases<SnapshotCase, 8>("snapshot");
inline const auto& snapshot_changes = reference_file.changes<147>("snapshot");

enum StateBuffer : int8_t {
    state_player,
    state_units,
    state_nav,
    state_options,
    state_settings,
    state_game
};

struct StateCase {
    oa::test::Ref p_player{};
    uint32_t player_id{};
    uint32_t player_tick{};
    oa::test::Ref player_first{};
    oa::test::Ref player_last{};
    uint16_t player_base{};
    uint16_t player_limit{};
    uint8_t player_index{};
    uint16_t units_type0{};
    uint16_t units_slot0{};
    oa::test::Ref units_motion0{};
    oa::test::Ref units_seat0{};
    uint32_t units_flags0{};
    uint16_t units_type1{};
    uint16_t units_slot1{};
    oa::test::Ref units_motion1{};
    oa::test::Ref units_seat1{};
    uint32_t units_flags1{};
    uint16_t units_type2{};
    uint16_t units_slot2{};
    oa::test::Ref units_motion2{};
    oa::test::Ref units_seat2{};
    uint32_t units_flags2{};
    uint16_t units_type3{};
    uint16_t units_slot3{};
    oa::test::Ref units_motion3{};
    oa::test::Ref units_seat3{};
    uint32_t units_flags3{};
    oa::test::Ref nav_self{};
    oa::test::Ref nav_methods{};
    oa::test::Ref options_settings{};
    int32_t settings_modulus{};
    uint32_t game_width{};
    uint32_t game_tick{};
    oa::test::Ref root{};
    oa::test::Ref preferences{};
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

enum StateCalled : uint8_t { state_calls_dirty, state_calls_write, state_calls_broadcast };

using StateCall = oa::test::Call<StateCalled, 3>;

inline const auto& state_cases = reference_file.cases<StateCase, 10>("state");
inline const auto& state_changes = reference_file.changes<11>("state");
inline const auto& state_calls = reference_file.calls<StateCalled, 3, 113>("state");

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

/// A player with more units than the store holds is refused, and the names already kept stay.
void test_full_catalogue() {
    Fixture f;
    f.exchange.storage[9] = std::span(f.storage[9]).first(1);
    constexpr uint8_t names[] = "Axe Blue Crow";
    OA_CHECK(!net_handle_unit_name_list(f.exchange, 9, names));
    OA_CHECK(f.sends == 0);
    const auto& list = f.exchange.list.names[9];
    OA_CHECK(list.names_end - list.names_begin == 1);
    OA_CHECK(std::string_view(f.storage[9][0].text) == "Axe");
    OA_CHECK(f.storage[9][1].text[0] == '\0');
    // A name it already has needs no room.
    constexpr uint8_t again[] = "axe Axe";
    OA_CHECK(net_handle_unit_name_list(f.exchange, 9, again));
    OA_CHECK(f.sends == 1);
}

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
    test_full_catalogue();
    test_snapshot();
    test_state();
    return oa::test::check_exit_status();
}
