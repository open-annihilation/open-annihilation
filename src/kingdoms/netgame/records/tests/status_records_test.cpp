// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Placement exchange, mana, counter, colours, host selection and send intervals.
#include "oa/kingdoms/netgame/records.hpp"
#include "oa/netgame/transport/frame.hpp"
#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstring>
#include <span>
#include <vector>

namespace {
using namespace oa::kingdoms;
using namespace oa::kingdoms::netgame::records;
namespace victory = oa::kingdoms::sim::scenario::victory;
enum class Operation { direct, broadcast, guaranteed, delay, won };

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/netgame/records/tests/cases/status_records_test.txt"
};

enum ResourceBuffer : int8_t { resource_game };

struct ResourceCase {
    uint8_t sender{};
    uint8_t target{};
    /// Bit pattern.
    uint32_t amount{};
    uint8_t hops{};
    uint32_t game_first_id{};
    uint8_t game_first_status{};
    uint32_t game_last_id{};
    uint8_t game_last_status{};
    oa::test::Ref match{};
    /// Index into resource_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ResourceCalled : uint8_t { resource_calls_guaranteed };

inline const auto& resource_cases = reference_file.cases<ResourceCase, 4>("resource");
inline const auto& resource_calls = reference_file.calls<ResourceCalled, 4, 4>("resource");

/// Payloads in call order, empty for calls without a packet.
const std::vector<uint8_t> resource_payloads[] = {
    {0x28, 0x03, 0x00, 0x00, 0x62, 0x41},
    {0x28, 0x00, 0x00, 0x00, 0x00, 0x80},
    {0x28, 0xff, 0x56, 0x34, 0xc2, 0x7f},
    {0x28, 0x01, 0x00, 0x00, 0xc0, 0xbf},
};

enum ColourBuffer : int8_t { colour_game };

struct ColourCase {
    oa::test::Ref target{};
    uint8_t colour{};
    uint32_t game_first_id{};
    uint8_t game_first_status{};
    uint32_t game_last_id{};
    uint8_t game_last_status{};
    oa::test::Ref match{};
    /// Index into colour_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ColourCalled : uint8_t { colour_calls_direct };

inline const auto& colour_cases = reference_file.cases<ColourCase, 4>("colour");
inline const auto& colour_calls = reference_file.calls<ColourCalled, 4, 4>("colour");

/// Payloads in call order, empty for calls without a packet.
const std::vector<uint8_t> colour_payloads[] = {
    {0x17, 0x06},
    {0x17, 0x00},
    {0x17, 0xff},
    {0x17, 0x04},
};

enum RequestBuffer : int8_t { request_game, request_setups };

struct RequestCase {
    uint32_t sender{};
    uint8_t colour{};
    uint32_t game_first_id{};
    uint8_t game_first_status{};
    uint32_t game_last_id{};
    uint8_t game_last_status{};
    oa::test::Ref game_info0{};
    oa::test::Ref game_info1{};
    oa::test::Ref game_info2{};
    oa::test::Ref game_info3{};
    oa::test::Ref game_info4{};
    oa::test::Ref game_info5{};
    oa::test::Ref game_info6{};
    oa::test::Ref game_info7{};
    oa::test::Ref game_info8{};
    oa::test::Ref game_info9{};
    uint8_t setups_first_host{};
    uint8_t setups_last_host{};
    oa::test::Ref match{};
    /// Index into request_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum RequestCalled : uint8_t { request_calls_direct, request_calls_broadcast };

inline const auto& request_cases = reference_file.cases<RequestCase, 4>("request");
inline const auto& request_calls = reference_file.calls<RequestCalled, 4, 4>("request");

/// Payloads in call order, empty for calls without a packet.
const std::vector<uint8_t> request_payloads[] = {
    {0x16, 0x09},
    {0x16, 0x02},
    {0x16, 0x04},
    {0x16, 0x03},
};

struct PaceCase {
    int32_t rate{};
    uint32_t enabled{};
    uint32_t interval{};
    uint32_t ticks0{};
    uint32_t ticks1{};
    uint32_t ticks2{};
    uint32_t ticks3{};
    uint32_t ticks4{};
    uint32_t ticks5{};
    uint32_t ticks6{};
    uint32_t ticks7{};
    uint32_t ticks8{};
    uint32_t ticks9{};
    uint32_t ticks10{};
    bool enabled_written{};
    uint32_t enabled_after{};
    bool interval_written{};
    uint32_t interval_after{};
    bool ticks0_written{};
    uint32_t ticks0_after{};
    bool ticks1_written{};
    uint32_t ticks1_after{};
    bool ticks2_written{};
    uint32_t ticks2_after{};
    bool ticks3_written{};
    uint32_t ticks3_after{};
    bool ticks4_written{};
    uint32_t ticks4_after{};
    bool ticks5_written{};
    uint32_t ticks5_after{};
    bool ticks6_written{};
    uint32_t ticks6_after{};
    bool ticks7_written{};
    uint32_t ticks7_after{};
    bool ticks8_written{};
    uint32_t ticks8_after{};
    bool ticks9_written{};
    uint32_t ticks9_after{};
    bool ticks10_written{};
    uint32_t ticks10_after{};
    /// Index into pace_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum PaceCalled : uint8_t { pace_calls_notice };

inline const auto& pace_cases = reference_file.cases<PaceCase, 9>("pace");
inline const auto& pace_calls = reference_file.calls<PaceCalled, 2, 8>("pace");

enum PlacementBuffer : int8_t { placement_game };

struct PlacementCase {
    oa::test::Ref source{};
    oa::test::Ref target{};
    uint8_t flag{};
    uint32_t game_first_id{};
    uint8_t game_first_status{};
    uint32_t game_last_id{};
    uint8_t game_last_status{};
    uint32_t game_used{};
    uint8_t game_blocked{};
    uint8_t game_other_blocked{};
    uint16_t game_x{};
    uint16_t game_y{};
    uint32_t game_c{};
    int32_t game_tick{};
    uint32_t game_d{};
    oa::test::Ref match{};
    /// Index into placement_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum PlacementCalled : uint8_t { placement_calls_direct, placement_calls_broadcast };

inline const auto& placement_cases = reference_file.cases<PlacementCase, 7>("placement");
inline const auto& placement_calls = reference_file.calls<PlacementCalled, 4, 2>("placement");

/// Payloads in call order, empty for calls without a packet.
const std::vector<uint8_t> placement_payloads[] = {
    {0x24, 0x00, 0x00, 0x80, 0xff, 0xff, 0xff, 0x7f, 0x00, 0x00, 0x78, 0x56, 0x34,
     0x12, 0xeb, 0xff, 0xff, 0xff, 0x55, 0x66, 0x77, 0x88, 0x00, 0x00, 0x00, 0x00},
    {0x24, 0xbf, 0x77, 0x77, 0x00, 0x00, 0xff, 0xff, 0xff, 0xff, 0x78, 0x56, 0x34,
     0x12, 0xeb, 0xff, 0xff, 0xff, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00},
};

enum HandshakeBuffer : int8_t { handshake_game, handshake_setup };

struct HandshakeCase {
    uint32_t game_first_id{};
    uint8_t game_first_status{};
    uint32_t game_last_id{};
    uint8_t game_last_status{};
    uint32_t game_used{};
    uint8_t game_blocked{};
    uint8_t game_other_blocked{};
    uint16_t game_x{};
    uint16_t game_y{};
    uint32_t game_c{};
    int32_t game_tick{};
    uint32_t game_d{};
    uint32_t game_other_used{};
    uint32_t game_other_d{};
    uint8_t game_index{};
    uint8_t game_flag{};
    uint8_t game_ack{};
    uint8_t game_held{};
    uint32_t game_middle_id{};
    uint32_t game_middle_used{};
    uint8_t game_middle_status{};
    uint32_t game_middle_d{};
    uint8_t game_middle_blocked{};
    uint8_t game_middle_index{};
    uint8_t game_middle_flag{};
    uint8_t game_middle_held{};
    uint32_t game_spare_used{};
    uint8_t game_spare_status{};
    uint32_t game_spare_d{};
    oa::test::Ref game_remote{};
    oa::test::Ref game_first_setup{};
    oa::test::Ref game_middle_setup{};
    uint8_t game_sentinel_flag{};
    uint8_t game_sentinel_held{};
    uint8_t game_sentinel_ack{};
    uint8_t setup_role{};
    uint8_t setup_first_role{};
    oa::test::Ref match{};
    uint32_t result{};
    /// Index into handshake_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum HandshakeCalled : uint8_t { handshake_calls_direct, handshake_calls_delay };

inline const auto& handshake_cases = reference_file.cases<HandshakeCase, 35>("handshake");
inline const auto& handshake_calls = reference_file.calls<HandshakeCalled, 4, 52>("handshake");

/// Payloads in call order, empty for calls without a packet.
const std::vector<uint8_t> handshake_payloads[] = {
    {0x24, 0x01, 0x00, 0x80, 0xff, 0xff, 0xff, 0x7f, 0x00, 0x00, 0x78, 0x56, 0x34,
     0x12, 0xeb, 0xff, 0xff, 0xff, 0x55, 0x66, 0x77, 0x88, 0x00, 0x00, 0x00, 0x00},
    {},
    {},
    {0x24, 0x01, 0x00, 0x80, 0xff, 0xff, 0xff, 0x7f, 0x00, 0x00, 0x78, 0x56, 0x34,
     0x12, 0xeb, 0xff, 0xff, 0xff, 0x55, 0x66, 0x77, 0x88, 0x00, 0x00, 0x00, 0x00},
    {},
    {0x24, 0x01, 0x00, 0x80, 0xff, 0xff, 0xff, 0x7f, 0x00, 0x00, 0x78, 0x56, 0x34,
     0x12, 0xeb, 0xff, 0xff, 0xff, 0x55, 0x66, 0x77, 0x88, 0x00, 0x00, 0x00, 0x00},
    {},
    {0x24, 0x01, 0x00, 0x80, 0xff, 0xff, 0xff, 0x7f, 0x00, 0x00, 0x78, 0x56, 0x34,
     0x12, 0xeb, 0xff, 0xff, 0xff, 0x55, 0x66, 0x77, 0x88, 0x00, 0x00, 0x00, 0x00},
    {},
    {},
    {},
    {0x24, 0x01, 0x00, 0x80, 0xff, 0xff, 0xff, 0x7f, 0x00, 0x00, 0x78, 0x56, 0x34,
     0x12, 0xeb, 0xff, 0xff, 0xff, 0x55, 0x66, 0x77, 0x88, 0x00, 0x00, 0x00, 0x00},
    {},
    {},
    {},
    {},
    {},
    {},
    {},
    {},
    {},
    {},
    {},
    {},
    {0x24, 0x01, 0x00, 0x80, 0xff, 0xff, 0xff, 0x7f, 0x00, 0x00, 0x78, 0x56, 0x34,
     0x12, 0xeb, 0xff, 0xff, 0xff, 0x55, 0x66, 0x77, 0x88, 0x00, 0x00, 0x00, 0x00},
    {0x24, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
     0x00, 0x00, 0x00, 0x00, 0x00, 0x07, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00},
    {},
    {0x24, 0x01, 0x00, 0x80, 0xff, 0xff, 0xff, 0x7f, 0x00, 0x00, 0x78, 0x56, 0x34,
     0x12, 0xeb, 0xff, 0xff, 0xff, 0x55, 0x66, 0x77, 0x88, 0x00, 0x00, 0x00, 0x00},
    {0x24, 0x01, 0x00, 0x80, 0xff, 0xff, 0xff, 0x7f, 0x00, 0x00, 0x78, 0x56, 0x34,
     0x12, 0xeb, 0xff, 0xff, 0xff, 0x55, 0x66, 0x77, 0x88, 0x00, 0x00, 0x00, 0x00},
    {},
    {0x24, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
     0x00, 0x00, 0x00, 0x00, 0x00, 0x08, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00},
    {},
    {},
    {0x24, 0x01, 0x00, 0x80, 0xff, 0xff, 0xff, 0x7f, 0x00, 0x00, 0x78, 0x56, 0x34,
     0x12, 0xeb, 0xff, 0xff, 0xff, 0x55, 0x66, 0x77, 0x88, 0x00, 0x00, 0x00, 0x00},
    {},
    {},
    {0x24, 0x01, 0x00, 0x80, 0xff, 0xff, 0xff, 0x7f, 0x00, 0x00, 0x78, 0x56, 0x34,
     0x12, 0xeb, 0xff, 0xff, 0xff, 0x55, 0x66, 0x77, 0x88, 0x00, 0x00, 0x00, 0x00},
    {},
    {},
    {0x24, 0x01, 0x00, 0x80, 0xff, 0xff, 0xff, 0x7f, 0x00, 0x00, 0x78, 0x56, 0x34,
     0x12, 0xeb, 0xff, 0xff, 0xff, 0x55, 0x66, 0x77, 0x88, 0x00, 0x00, 0x00, 0x00},
    {},
    {},
    {},
    {},
    {0x24, 0x01, 0x00, 0x80, 0xff, 0xff, 0xff, 0x7f, 0x00, 0x00, 0x78, 0x56, 0x34,
     0x12, 0xeb, 0xff, 0xff, 0xff, 0x55, 0x66, 0x77, 0x88, 0x00, 0x00, 0x00, 0x00},
    {},
    {0x24, 0x01, 0x00, 0x80, 0xff, 0xff, 0xff, 0x7f, 0x00, 0x00, 0x78, 0x56, 0x34,
     0x12, 0xeb, 0xff, 0xff, 0xff, 0x55, 0x66, 0x77, 0x88, 0x00, 0x00, 0x00, 0x00},
    {},
    {0x24, 0x01, 0x00, 0x80, 0xff, 0xff, 0xff, 0x7f, 0x00, 0x00, 0x78, 0x56, 0x34,
     0x12, 0xeb, 0xff, 0xff, 0xff, 0x55, 0x66, 0x77, 0x88, 0x00, 0x00, 0x00, 0x00},
    {},
    {0x24, 0x01, 0x00, 0x80, 0xff, 0xff, 0xff, 0x7f, 0x00, 0x00, 0x78, 0x56, 0x34,
     0x12, 0xeb, 0xff, 0xff, 0xff, 0x55, 0x66, 0x77, 0x88, 0x00, 0x00, 0x00, 0x00},
    {},
};

enum ReceiveBuffer : int8_t { receive_game, receive_packet, receive_control };

struct ReceiveCase {
    oa::test::Ref record{};
    oa::test::Ref source{};
    uint32_t game_first_id{};
    uint8_t game_first_status{};
    uint32_t game_last_id{};
    uint8_t game_last_status{};
    uint32_t game_used{};
    uint8_t game_blocked{};
    uint8_t game_other_blocked{};
    uint16_t game_x{};
    uint16_t game_y{};
    uint32_t game_c{};
    int32_t game_tick{};
    uint32_t game_d{};
    uint32_t game_other_used{};
    uint32_t game_other_d{};
    uint8_t game_index{};
    uint8_t game_flag{};
    uint8_t game_ack{};
    uint8_t game_held{};
    uint32_t game_middle_id{};
    uint32_t game_middle_used{};
    uint8_t game_middle_status{};
    uint32_t game_middle_d{};
    uint8_t game_middle_blocked{};
    uint8_t game_middle_index{};
    uint8_t game_middle_flag{};
    uint8_t game_middle_held{};
    uint32_t game_spare_used{};
    uint8_t game_spare_status{};
    uint8_t game_spare_held{};
    uint8_t game_last_held{};
    oa::test::Ref game_mission{};
    uint8_t game_sentinel_flag{};
    uint8_t game_sentinel_held{};
    uint8_t game_sentinel_ack{};
    uint8_t packet_data[26]{};
    oa::test::Ref match{};
    /// Index into receive_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into receive_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ReceiveCalled : uint8_t { receive_calls_direct, receive_calls_won };

inline const auto& receive_cases = reference_file.cases<ReceiveCase, 29>("receive");
inline const auto& receive_changes = reference_file.changes<295>("receive");
inline const auto& receive_calls = reference_file.calls<ReceiveCalled, 4, 72>("receive");

/// Payloads in call order, empty for calls without a packet.
const std::vector<uint8_t> receive_payloads[] = {
    {0x25, 0x01, 0x00},
    {},
    {0x24, 0x01, 0x00, 0x80, 0xff, 0xff, 0xff, 0x7f, 0x00, 0x00, 0x78, 0x56, 0x34,
     0x12, 0xeb, 0xff, 0xff, 0xff, 0x55, 0x66, 0x77, 0x88, 0x00, 0x00, 0x00, 0x00},
    {0x25, 0x01, 0x00},
    {},
    {0x25, 0x01, 0x01},
    {},
    {0x25, 0x01, 0x00},
    {},
    {0x24, 0x01, 0x00, 0x80, 0xff, 0xff, 0xff, 0x7f, 0x00, 0x00, 0x78, 0x56, 0x34,
     0x12, 0xeb, 0xff, 0xff, 0xff, 0x55, 0x66, 0x77, 0x88, 0x00, 0x00, 0x00, 0x00},
    {0x25, 0x01, 0x01},
    {},
    {0x25, 0x01, 0x01},
    {},
    {0x25, 0x01, 0x00},
    {},
    {0x24, 0x01, 0x00, 0x80, 0xff, 0xff, 0xff, 0x7f, 0x00, 0x00, 0x78, 0x56, 0x34,
     0x12, 0xeb, 0xff, 0xff, 0xff, 0x55, 0x66, 0x77, 0x88, 0x00, 0x00, 0x00, 0x00},
    {0x25, 0x01, 0x00},
    {},
    {0x24, 0x01, 0x00, 0x80, 0xff, 0xff, 0xff, 0x7f, 0x00, 0x00, 0x78, 0x56, 0x34,
     0x12, 0xeb, 0xff, 0xff, 0xff, 0x55, 0x66, 0x77, 0x88, 0x00, 0x00, 0x00, 0x00},
    {0x25, 0x01, 0x00},
    {},
    {0x24, 0x01, 0x00, 0x80, 0xff, 0xff, 0xff, 0x7f, 0x00, 0x00, 0x78, 0x56, 0x34,
     0x12, 0xeb, 0xff, 0xff, 0xff, 0x55, 0x66, 0x77, 0x88, 0x00, 0x00, 0x00, 0x00},
    {0x25, 0x01, 0x00},
    {},
    {0x24, 0x01, 0x00, 0x80, 0xff, 0xff, 0xff, 0x7f, 0x00, 0x00, 0x78, 0x56, 0x34,
     0x12, 0xeb, 0xff, 0xff, 0xff, 0x55, 0x66, 0x77, 0x88, 0x00, 0x00, 0x00, 0x00},
    {0x25, 0x01, 0x00},
    {},
    {0x24, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
     0x00, 0x00, 0x00, 0x00, 0x00, 0x07, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00},
    {0x25, 0x01, 0x00},
    {},
    {0x24, 0x01, 0x00, 0x80, 0xff, 0xff, 0xff, 0x7f, 0x00, 0x00, 0x78, 0x56, 0x34,
     0x12, 0xeb, 0xff, 0xff, 0xff, 0x55, 0x66, 0x77, 0x88, 0x00, 0x00, 0x00, 0x00},
    {0x25, 0x01, 0x00},
    {},
    {0x24, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
     0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00},
    {0x25, 0x01, 0x00},
    {},
    {0x24, 0x01, 0x00, 0x80, 0xff, 0xff, 0xff, 0x7f, 0x00, 0x00, 0x78, 0x56, 0x34,
     0x12, 0xeb, 0xff, 0xff, 0xff, 0x55, 0x66, 0x77, 0x88, 0x00, 0x00, 0x00, 0x00},
    {0x25, 0x01, 0x00},
    {},
    {0x24, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
     0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00},
    {0x25, 0x01, 0x01},
    {},
    {0x25, 0x01, 0x00},
    {},
    {0x24, 0x01, 0x00, 0x80, 0xff, 0xff, 0xff, 0x7f, 0x00, 0x00, 0x78, 0x56, 0x34,
     0x12, 0xeb, 0xff, 0xff, 0xff, 0x55, 0x66, 0x77, 0x88, 0x00, 0x00, 0x00, 0x00},
    {0x25, 0x01, 0x00},
    {},
    {0x24, 0x01, 0x00, 0x80, 0xff, 0xff, 0xff, 0x7f, 0x00, 0x00, 0x78, 0x56, 0x34,
     0x12, 0xeb, 0xff, 0xff, 0xff, 0x55, 0x66, 0x77, 0x88, 0x00, 0x00, 0x00, 0x00},
    {0x25, 0x01, 0x00},
    {},
    {0x24, 0x01, 0x00, 0x80, 0xff, 0xff, 0xff, 0x7f, 0x00, 0x00, 0x78, 0x56, 0x34,
     0x12, 0xeb, 0xff, 0xff, 0xff, 0x55, 0x66, 0x77, 0x88, 0x00, 0x00, 0x00, 0x00},
    {0x25, 0x01, 0x00},
    {},
    {0x24, 0x01, 0x00, 0x80, 0xff, 0xff, 0xff, 0x7f, 0x00, 0x00, 0x78, 0x56, 0x34,
     0x12, 0xeb, 0xff, 0xff, 0xff, 0x55, 0x66, 0x77, 0x88, 0x00, 0x00, 0x00, 0x00},
    {0x25, 0x01, 0x01},
    {},
    {0x25, 0x01, 0x01},
    {},
    {0x25, 0x01, 0x00},
    {},
    {0x24, 0x01, 0x00, 0x80, 0xff, 0xff, 0xff, 0x7f, 0x00, 0x00, 0x78, 0x56, 0x34,
     0x12, 0xeb, 0xff, 0xff, 0xff, 0x55, 0x66, 0x77, 0x88, 0x00, 0x00, 0x00, 0x00},
    {0x25, 0x01, 0x00},
    {},
    {0x24, 0x01, 0x00, 0x80, 0xff, 0xff, 0xff, 0x7f, 0x00, 0x00, 0x78, 0x56, 0x34,
     0x12, 0xeb, 0xff, 0xff, 0xff, 0x55, 0x66, 0x77, 0x88, 0x00, 0x00, 0x00, 0x00},
    {0x25, 0x01, 0x00},
    {},
    {0x25, 0x01, 0x00},
    {},
    {0x25, 0x01, 0x00},
    {},
    {0x24, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
     0x00, 0x00, 0x00, 0x00, 0x00, 0x07, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00},
};

struct Event {
    Operation op{};
    uint32_t from{};
    uint32_t to{};
    std::vector<uint8_t> bytes{};
};

struct Fixture {
    KingdomsGame game{};
    KingdomsPlayerInfo info[10]{};
    RecordSession delivery{game};
    StatusSession session{delivery, info};
    std::vector<Event> events{};
    victory::Controller controller{};
    sim::core::units::MissionHeader mission{1};
    sim::core::session::SeatInfoHooks seats{};
    victory::Hooks hooks{};
    StatusVictory end{controller, mission, seats, hooks};
    std::vector<int64_t> victory_answers{};
    size_t victories{};
    std::span<const uint8_t> expected_at_send{};

    explicit Fixture(const auto& c) {
        game.players[0].directplay_id = c.game_first_id;
        game.players[0].status = c.game_first_status;
        game.players[9].directplay_id = c.game_last_id;
        game.players[9].status = c.game_last_status;
        game.send_enable = 1;
        delivery.queued = true;
        delivery.hooks.context = this;
        delivery.hooks.directed =
            [](void* context, uint32_t from, uint32_t to, std::span<const uint8_t> b) {
                auto& f = *static_cast<Fixture*>(context);
                if (!f.expected_at_send.empty())
                    OA_CHECK(std::memcmp(&f.game, f.expected_at_send.data(), sizeof f.game) == 0);
                f.events.push_back({Operation::direct, from, to, {b.begin(), b.end()}});
                return 1u;
            };
        delivery.hooks.enqueue = [](void* context, uint32_t from, std::span<const uint8_t> b) {
            static_cast<Fixture*>(context)->events.push_back(
                {Operation::broadcast, from, 0, {b.begin(), b.end()}}
            );
            return 1u;
        };
        session.hooks.context = this;
        session.hooks.guaranteed =
            [](void* context, uint32_t from, uint32_t to, std::span<const uint8_t> b) {
                static_cast<Fixture*>(context)->events.push_back(
                    {Operation::guaranteed, from, to, {b.begin(), b.end()}}
                );
                return 1u;
            };
        session.hooks.delay = [](void* context, uint32_t ms) {
            static_cast<Fixture*>(context)->events.push_back({Operation::delay, ms});
        };
        controller.enabled = 1;
        hooks.context = this;
        hooks.campaign_victory = [](void* context, victory::Controller& list) {
            auto& f = *static_cast<Fixture*>(context);
            OA_CHECK(&list == &f.controller);
            f.events.push_back({Operation::won});
            OA_CHECK(f.victories < f.victory_answers.size());
            return f.victories < f.victory_answers.size() && f.victory_answers[f.victories++] != 0;
        };
    }

    KingdomsPlayer* player(auto ref) {
        if (ref.buffer < 0)
            return nullptr;
        for (auto& p : game.players) {
            const auto* base = reinterpret_cast<const uint8_t*>(&game);
            if (reinterpret_cast<const uint8_t*>(&p) - base == ref.offset)
                return &p;
        }
        OA_CHECK(false);
        return nullptr;
    }

    void placement(const auto& c) {
        auto& first = game.players[0];
        first.occupied = c.game_used;
        first.send_block = c.game_blocked;
        first.kills = c.game_x;
        first.losses = c.game_y;
        first.score = c.game_c;
        first.pos_tick = c.game_tick;
        first.units_built = c.game_d;
        game.players[9].send_block = c.game_other_blocked;
    }

    void roster(const auto& c) {
        placement(c);
        game.players[10].occupied = c.game_spare_used;
        game.players[10].status = c.game_spare_status;
        auto& last = game.players[9];
        last.occupied = c.game_other_used;
        last.units_built = c.game_other_d;
        last.index = c.game_index;
        auto& first = game.players[0];
        first.sync_flag[9] = c.game_flag;
        first.sync_ack[9] = c.game_ack;
        first.apply_block[9] = c.game_held;
        first.sync_flag[10] = c.game_sentinel_flag;
        first.sync_ack[10] = c.game_sentinel_ack;
        first.apply_block[10] = c.game_sentinel_held;
        auto& middle = game.players[1];
        middle.directplay_id = c.game_middle_id;
        middle.occupied = c.game_middle_used;
        middle.status = c.game_middle_status;
        middle.units_built = c.game_middle_d;
        middle.send_block = c.game_middle_blocked;
        middle.index = c.game_middle_index;
        middle.sync_flag[9] = c.game_middle_flag;
        middle.apply_block[9] = c.game_middle_held;
    }

    template <class Case, class Call, size_t N>
    void check(
        const Case& c,
        const Call (&calls)[N],
        const std::vector<uint8_t> (&payloads)[N],
        std::initializer_list<Operation> kinds
    ) const {
        OA_CHECK(events.size() == c.call_count);
        for (size_t i = 0; i < std::min<size_t>(events.size(), c.call_count); ++i) {
            const auto& got = events[i];
            const auto at = c.first_call + i;
            const auto& call = calls[at];
            const auto op = kinds.begin()[call.called];
            OA_CHECK(got.op == op);
            OA_CHECK(got.bytes == payloads[at]);
            if (op == Operation::won) {
                OA_CHECK(call.arguments[0].buffer == receive_control);
                OA_CHECK(call.arguments[0].offset == 0);
                continue;
            }
            OA_CHECK(got.from == call.arguments[0].offset);
            if (op == Operation::delay)
                continue;
            if (op != Operation::broadcast)
                OA_CHECK(got.to == call.arguments[1].offset);
            OA_CHECK(
                static_cast<int64_t>(got.bytes.size()) ==
                call.arguments[call.argument_count - 1].offset
            );
        }
    }
};

void counters_and_mana() {
    for (const auto& c : resource_cases) {
        Fixture f(c);
        net_send_shared_resource(
            f.session, c.sender, c.target, std::bit_cast<float>(c.amount), c.hops
        );
        f.check(c, resource_calls, resource_payloads, {Operation::guaranteed});
    }
}

void host_and_colours() {
    for (const auto& c : colour_cases) {
        Fixture f(c);
        net_send_colour(f.delivery, f.player(c.target), c.colour);
        f.check(c, colour_calls, colour_payloads, {Operation::direct});
    }
    for (const auto& c : request_cases) {
        Fixture f(c);
        f.game.players[0].occupied = 1;
        f.game.players[9].occupied = 1;
        f.info[0].host = c.setups_first_host;
        f.info[9].host = c.setups_last_host;
        net_send_colour_request(f.session, c.sender, c.colour);
        f.check(c, request_calls, request_payloads, {Operation::direct, Operation::broadcast});
    }
}

void pacing() {
    for (const auto& c : pace_cases) {
        const auto p = oa::netgame::send_pacing(c.rate);
        OA_CHECK(p.layer_enabled == c.interval_written);
        if (c.enabled_written) {
            OA_CHECK(!p.layer_enabled && c.enabled_after == 0);
            OA_CHECK(c.call_count == 0);
            continue;
        }
        OA_CHECK(static_cast<uint32_t>(p.interval_ms) == c.interval_after);
        OA_CHECK(c.call_count == 1);
        OA_CHECK(p.interval_ms == pace_calls[c.first_call].arguments[1].offset);
        for (auto ticks :
             {c.ticks0_after,
              c.ticks1_after,
              c.ticks2_after,
              c.ticks3_after,
              c.ticks4_after,
              c.ticks5_after,
              c.ticks6_after,
              c.ticks7_after,
              c.ticks8_after,
              c.ticks9_after,
              c.ticks10_after})
            OA_CHECK(p.ticks_between_sends == ticks);
        // A positive rate can update all intervals while the queue remains off.
        if (!c.enabled)
            OA_CHECK(p.layer_enabled && !c.enabled_written);
    }
}

void send_placement() {
    for (const auto& c : placement_cases) {
        Fixture f(c);
        f.placement(c);
        net_send_player_status(f.session, *f.player(c.source), f.player(c.target), c.flag);
        f.check(c, placement_calls, placement_payloads, {Operation::direct, Operation::broadcast});
    }
}

void handshake() {
    for (const auto& c : handshake_cases) {
        Fixture f(c);
        f.roster(c);
        KingdomsNetPlayerSetup setup{};
        setup.role = c.setup_first_role;
        f.info[0] = f.info[1] = std::bit_cast<KingdomsPlayerInfo>(setup);
        setup.role = c.setup_role;
        f.info[9] = std::bit_cast<KingdomsPlayerInfo>(setup);
        f.game.players[10].units_built = c.game_spare_d;
        const auto before = f.game;
        OA_CHECK(net_send_status_handshake(f.session) == c.result);
        f.check(c, handshake_calls, handshake_payloads, {Operation::direct, Operation::delay});
        OA_CHECK(std::memcmp(&f.game, &before, sizeof before) == 0);
    }
}

void receive_placement() {
    for (const auto& c : receive_cases) {
        Fixture f(c);
        f.roster(c);
        f.game.players[9].apply_block[9] = c.game_last_held;
        f.game.players[10].apply_block[9] = c.game_spare_held;
        for (const auto& call : std::span(receive_calls).subspan(c.first_call, c.call_count))
            if (call.called == receive_calls_won)
                f.victory_answers.push_back(call.result.offset);
        auto expected = std::bit_cast<std::array<uint8_t, sizeof(KingdomsGame)>>(f.game);
        for (const auto& change :
             std::span(receive_changes).subspan(c.first_change, c.change_count)) {
            OA_CHECK(change.buffer == receive_game);
            expected.at(change.offset) = change.value;
        }
        // With a single responding seat the placement and its mark precede the first send.
        if (f.victory_answers.size() == 1)
            f.expected_at_send = expected;
        const auto record = std::bit_cast<wire::PlayerStatus>(c.packet_data);
        net_handle_player_status(f.session, record, f.player(c.source), f.end);
        OA_CHECK(f.victories == f.victory_answers.size());
        OA_CHECK(std::memcmp(&f.game, expected.data(), expected.size()) == 0);
        f.check(c, receive_calls, receive_payloads, {Operation::direct, Operation::won});
    }
}
} // namespace

int main() {
    counters_and_mana();
    host_and_colours();
    pacing();
    send_placement();
    handshake();
    receive_placement();
    return oa::test::check_exit_status();
}
