// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Session messages, their delivery order and every change to match state.
#include "oa/kingdoms/netgame/records.hpp"

#include "oa/kingdoms/sim/combat/announcements.hpp"
#include "oa/kingdoms/sim/combat/shots.hpp"
#include "oa/kingdoms/sim/movement/carry_links.hpp"
#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace {
using namespace oa::kingdoms;
using namespace oa::kingdoms::netgame::records;
using Bytes = std::span<const uint8_t>;
using Packet = std::vector<uint8_t>;

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/netgame/records/tests/cases/session_records_test.txt"
};

enum AimBuffer : int8_t { aim_game, aim_unit };

struct AimCase {
    oa::test::Ref subject{};
    uint32_t heading{};
    uint32_t pitch{};
    uint8_t piece{};
    uint8_t game_enabled{};
    uint32_t game_occupied{};
    uint32_t game_id{};
    uint8_t game_status{};
    uint16_t unit_slot{};
    oa::test::Ref unit_seat{};
    uint32_t unit_flags{};
    oa::test::Ref root{};
    /// Index into aim_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum AimCalled : uint8_t { aim_calls_broadcast };

inline const auto& aim_cases = reference_file.cases<AimCase, 6>("aim");
inline const auto& aim_calls = reference_file.calls<AimCalled, 3, 3>("aim");

constexpr std::string_view aim_events[] = {"broadcast"};
// Bytes handed to the send calls, in case order.
const std::vector<Packet> aim_packets[] = {
    {
        {15, 173, 195, 172, 5, 195},
    },
    {
        {15, 173, 195, 172, 5, 195},
    },
    {},
    {},
    {},
    {
        {15, 173, 195, 172, 5, 195},
    },
};

enum AllianceBuffer : int8_t { alliance_game, alliance_packet };

struct AllianceCase {
    uint32_t first{};
    uint32_t second{};
    uint8_t value{};
    oa::test::Ref game_packet{};
    oa::test::Ref root{};
    uint32_t queued{};
    uint32_t result{};
    /// Index into alliance_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into alliance_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum AllianceCalled : uint8_t { alliance_calls_direct, alliance_calls_flush };

inline const auto& alliance_cases = reference_file.cases<AllianceCase, 2>("alliance");
inline const auto& alliance_changes = reference_file.changes<20>("alliance");
inline const auto& alliance_calls = reference_file.calls<AllianceCalled, 4, 3>("alliance");

constexpr std::string_view alliance_events[] = {"direct", "flush"};
// Bytes handed to the send calls, in case order.
const std::vector<Packet> alliance_packets[] = {
    {
        {33, 205, 171, 52, 18, 152, 186, 220, 254, 171},
    },
    {
        {33, 205, 171, 52, 18, 152, 186, 220, 254, 171},
    },
};

enum ApplyBuffer : int8_t { apply_game, apply_info, apply_mission, apply_packet };

struct ApplyCase {
    uint32_t first{};
    uint32_t second{};
    uint8_t value{};
    oa::test::Ref game_packet{};
    oa::test::Ref game_setup{};
    oa::test::Ref game_mission{};
    uint8_t game_a{};
    uint8_t game_b{};
    uint32_t game_occupied{};
    uint32_t game_other{};
    uint8_t game_idx{};
    uint8_t info_role{};
    uint32_t mission_mode{};
    oa::test::Ref root{};
    uint32_t queued{};
    uint32_t result{};
    /// Index into apply_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into apply_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ApplyCalled : uint8_t { apply_calls_direct, apply_calls_update };

inline const auto& apply_cases = reference_file.cases<ApplyCase, 10>("apply");
inline const auto& apply_changes = reference_file.changes<25>("apply");
inline const auto& apply_calls = reference_file.calls<ApplyCalled, 4, 9>("apply");

constexpr std::string_view apply_events[] = {"direct", "update"};
// Bytes handed to the send calls, in case order.
const std::vector<Packet> apply_packets[] = {
    {},
    {
        {33, 12, 0, 0, 0, 42, 0, 0, 0, 171},
    },
    {
        {33, 12, 0, 0, 0, 42, 0, 0, 0, 171},
    },
    {},
    {
        {33, 12, 0, 0, 0, 42, 0, 0, 0, 171},
    },
    {},
    {},
    {},
    {},
    {},
};

enum ChatBuffer : int8_t { chat_game, chat_packet, chat_text };

struct ChatCase {
    oa::test::Ref to{};
    oa::test::Ref line{};
    oa::test::Ref game_packet{};
    oa::test::Ref root{};
    uint32_t copy_api{};
    /// Index into chat_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into chat_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ChatCalled : uint8_t { chat_calls_copy, chat_calls_direct };

inline const auto& chat_cases = reference_file.cases<ChatCase, 3>("chat");
inline const auto& chat_changes = reference_file.changes<308>("chat");
inline const auto& chat_calls = reference_file.calls<ChatCalled, 4, 6>("chat");

constexpr std::string_view chat_events[] = {"copy", "direct"};
// Bytes handed to the send calls, in case order.
const std::vector<Packet> chat_packets[] = {
    {
        {5,   72,  101, 108, 108, 111, 0,   165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165,
         165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165,
         165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165,
         165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165,
         165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165,
         165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165,
         165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165,
         165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165,
         165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165,
         165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165,
         165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165,
         165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165,
         165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165,
         165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165,
         165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165,
         165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165,
         165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165},
    },
    {
        {5,   0,   165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165,
         165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165,
         165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165,
         165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165,
         165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165,
         165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165,
         165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165,
         165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165,
         165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165,
         165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165,
         165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165,
         165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165,
         165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165,
         165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165,
         165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165,
         165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165,
         165, 165, 165, 165, 165, 165, 165, 165, 165, 165, 165},
    },
    {
        {5,   122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122,
         122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122,
         122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122,
         122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122,
         122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122,
         122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122,
         122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122,
         122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122,
         122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122,
         122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122,
         122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122,
         122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122,
         122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122,
         122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122,
         122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122,
         122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 122,
         122, 122, 122, 122, 122, 122, 122, 122, 122, 122, 0},
    },
};

enum DisconnectBuffer : int8_t { disconnect_game, disconnect_packet };

struct DisconnectCase {
    uint32_t id{};
    oa::test::Ref game_packet{};
    uint8_t game_gate{};
    oa::test::Ref root{};
    uint32_t result{};
    /// Index into disconnect_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into disconnect_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum DisconnectCalled : uint8_t { disconnect_calls_drop, disconnect_calls_broadcast };

inline const auto& disconnect_cases = reference_file.cases<DisconnectCase, 5>("disconnect");
inline const auto& disconnect_changes = reference_file.changes<8>("disconnect");
inline const auto& disconnect_calls = reference_file.calls<DisconnectCalled, 3, 7>("disconnect");

constexpr std::string_view disconnect_events[] = {"drop", "broadcast"};
// Bytes handed to the send calls, in case order.
const std::vector<Packet> disconnect_packets[] = {
    {
        {26, 42, 0, 0, 0},
    },
    {
        {26, 12, 0, 0, 0},
    },
    {
        {26, 12, 0, 0, 0},
    },
    {
        {26, 12, 0, 0, 0},
    },
    {},
};

enum DispatchBuffer : int8_t {
    dispatch_game,
    dispatch_packet,
    dispatch_info,
    dispatch_pool,
    dispatch_units
};

struct DispatchCase {
    uint8_t game_enabled{};
    oa::test::Ref game_packet{};
    oa::test::Ref game_mission{};
    uint32_t game_source{};
    uint32_t game_dest{};
    uint32_t game_phase{};
    uint8_t game_status{};
    uint8_t game_gate{};
    uint32_t game_group{};
    uint8_t game_idx{};
    oa::test::Ref game_local{};
    oa::test::Ref game_remote{};
    oa::test::Ref game_pool{};
    oa::test::Ref game_first{};
    oa::test::Ref game_last{};
    uint8_t packet_data[12]{};
    oa::test::Ref packet_setup{};
    oa::test::Ref packet_join{};
    oa::test::Ref packet_name{};
    uint8_t info_host{};
    uint8_t info_flags{};
    uint8_t info_remote_host{};
    uint8_t info_option{};
    /// Bit pattern.
    uint32_t pool_level{};
    /// Bit pattern.
    uint32_t pool_cap{};
    /// Bit pattern.
    uint64_t pool_total{};
    uint32_t units_flags{};
    uint32_t units_script{};
    oa::test::Ref root{};
    uint32_t queued{};
    oa::test::Ref settings{};
    uint32_t phase_1{};
    uint32_t phase_2{};
    uint32_t phase_3{};
    uint32_t phase_4{};
    uint32_t phase_5{};
    uint32_t phase_6{};
    uint32_t phase_7{};
    uint32_t phase_8{};
    uint32_t phase_9{};
    uint32_t phase_10{};
    uint32_t phase_11{};
    uint32_t phase_12{};
    uint32_t phase_14{};
    uint32_t phase_15{};
    uint32_t phase_16{};
    uint32_t phase_17{};
    uint32_t phase_18{};
    uint32_t phase_19{};
    uint32_t phase_20{};
    uint32_t phase_21{};
    uint32_t phase_22{};
    uint32_t phase_23{};
    uint32_t phase_24{};
    uint32_t phase_25{};
    uint32_t phase_26{};
    uint32_t phase_27{};
    uint32_t phase_28{};
    uint32_t phase_29{};
    uint32_t phase_30{};
    uint32_t phase_31{};
    uint32_t phase_32{};
    uint32_t phase_33{};
    uint32_t phase_35{};
    uint32_t phase_36{};
    uint32_t phase_37{};
    uint32_t phase_38{};
    uint32_t phase_39{};
    uint32_t phase_40{};
    uint32_t phase_41{};
    uint32_t phase_42{};
    uint32_t phase_44{};
    uint32_t phase_45{};
    uint32_t phase_46{};
    uint32_t counter{};
    uint32_t result{};
    bool counter_written{};
    uint32_t counter_after{};
    /// Index into dispatch_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into dispatch_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum DispatchCalled : uint8_t {
    dispatch_calls_carry,
    dispatch_calls_death,
    dispatch_calls_activity,
    dispatch_calls_move,
    dispatch_calls_localize,
    dispatch_calls_format,
    dispatch_calls_version,
    dispatch_calls_receive,
    dispatch_calls_groups,
    dispatch_calls_timeout,
    dispatch_calls_tick,
    dispatch_calls_drop,
    dispatch_calls_broadcast,
    dispatch_calls_direct,
    dispatch_calls_colour,
    dispatch_calls_speed,
    dispatch_calls_share,
    dispatch_calls_tile,
    dispatch_calls_remove,
    dispatch_calls_chat,
    dispatch_calls_spawn,
    dispatch_calls_lock_object,
    dispatch_calls_lock,
    dispatch_calls_unlock,
    dispatch_calls_allocate,
    dispatch_calls_hit,
    dispatch_calls_rename,
    dispatch_calls_script,
    dispatch_calls_invoke,
    dispatch_calls_link,
    dispatch_calls_convert,
    dispatch_calls_team,
    dispatch_calls_sound,
    dispatch_calls_placement,
    dispatch_calls_win,
    dispatch_calls_lose,
    dispatch_calls_state,
    dispatch_calls_names,
    dispatch_calls_file,
    dispatch_calls_join,
    dispatch_calls_refresh,
    dispatch_calls_create,
    dispatch_calls_destroy
};

inline const auto& dispatch_cases = reference_file.cases<DispatchCase, 104>("dispatch");
inline const auto& dispatch_changes = reference_file.changes<479>("dispatch");
inline const auto& dispatch_calls = reference_file.calls<DispatchCalled, 9, 618>("dispatch");

constexpr std::string_view dispatch_events[] = {
    "carry",    "death",     "activity", "move",   "localize",  "format",      "version", "receive",
    "groups",   "timeout",   "tick",     "drop",   "broadcast", "direct",      "colour",  "speed",
    "share",    "tile",      "remove",   "chat",   "spawn",     "lock_object", "lock",    "unlock",
    "allocate", "hit",       "rename",   "script", "invoke",    "link",        "convert", "team",
    "sound",    "placement", "win",      "lose",   "state",     "names",       "file",    "join",
    "refresh",  "create",    "destroy"
};
// Bytes handed to the send calls, in case order.
const std::vector<Packet> dispatch_packets[] = {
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
    {},
    {},
    {},
    {},
    {},
    {
        {25, 42, 0, 0, 0, 6},
    },
    {},
    {
        {29, 12, 0, 0, 0},
    },
    {},
    {},
    {},
    {
        {32, 12, 0, 0, 0, 5},
    },
    {
        {32, 12, 0, 0, 0, 7},
    },
    {
        {32, 12, 0, 0, 0, 1},
    },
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
    {},
    {},
    {},
    {},
    {},
    {},
    {},
    {},
    {
        {25, 42, 0, 0, 0, 1},
    },
    {},
    {},
    {},
    {
        {25, 42, 0, 0, 0, 1},
    },
    {
        {25, 42, 0, 0, 0, 1},
        {25, 12, 0, 0, 0, 10},
    },
    {
        {25, 42, 0, 0, 0, 8},
    },
    {},
    {},
    {},
    {},
    {
        {25, 42, 0, 0, 0, 1},
    },
    {},
    {},
    {
        {26, 12, 0, 0, 0},
    },
    {
        {26, 12, 0, 0, 0},
    },
    {
        {26, 42, 0, 0, 0},
    },
    {
        {25, 42, 0, 0, 0, 45},
    },
    {},
    {},
    {},
    {},
    {},
    {},
    {
        {25, 12, 0, 0, 0, 1},
    },
    {
        {25, 42, 0, 0, 0, 8},
    },
    {
        {25, 42, 0, 0, 0, 3},
    },
    {},
    {
        {25, 42, 0, 0, 0, 9},
    },
    {},
    {},
    {},
    {},
    {},
};

enum FireBuffer : int8_t { fire_game, fire_unit };

struct FireCase {
    oa::test::Ref subject{};
    uint8_t piece{};
    uint8_t game_enabled{};
    uint32_t game_occupied{};
    uint32_t game_id{};
    uint8_t game_status{};
    uint16_t unit_slot{};
    oa::test::Ref unit_seat{};
    uint32_t unit_flags{};
    oa::test::Ref root{};
    /// Index into fire_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum FireCalled : uint8_t { fire_calls_broadcast };

inline const auto& fire_cases = reference_file.cases<FireCase, 6>("fire");
inline const auto& fire_calls = reference_file.calls<FireCalled, 3, 3>("fire");

constexpr std::string_view fire_events[] = {"broadcast"};
// Bytes handed to the send calls, in case order.
const std::vector<Packet> fire_packets[] = {
    {
        {16, 173, 195, 195},
    },
    {
        {16, 173, 195, 195},
    },
    {},
    {},
    {},
    {
        {16, 173, 195, 195},
    },
};

enum HostBuffer : int8_t { host_game, host_info };

struct HostCase {
    oa::test::Ref game_local{};
    oa::test::Ref game_remote{};
    uint32_t game_a{};
    uint32_t game_b{};
    uint8_t game_x{};
    uint8_t game_y{};
    oa::test::Ref root{};
    /// Index into host_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& host_cases = reference_file.cases<HostCase, 5>("host");
inline const auto& host_changes = reference_file.changes<5>("host");

enum LinkBuffer : int8_t { link_game, link_unit, link_target };

struct LinkCase {
    oa::test::Ref subject{};
    oa::test::Ref product{};
    uint8_t game_enabled{};
    uint32_t game_occupied{};
    uint32_t game_id{};
    uint8_t game_status{};
    uint16_t unit_slot{};
    oa::test::Ref unit_seat{};
    uint32_t unit_flags{};
    uint16_t target_slot{};
    oa::test::Ref root{};
    /// Index into link_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum LinkCalled : uint8_t { link_calls_broadcast };

inline const auto& link_cases = reference_file.cases<LinkCase, 2>("link");
inline const auto& link_calls = reference_file.calls<LinkCalled, 3, 2>("link");

constexpr std::string_view link_events[] = {"broadcast"};
// Bytes handed to the send calls, in case order.
const std::vector<Packet> link_packets[] = {
    {
        {18, 215, 17, 173, 195},
    },
    {
        {18, 215, 17, 173, 195},
    },
};

enum PingBuffer : int8_t { ping_game, ping_info };

struct PingCase {
    uint32_t game_stamp{};
    oa::test::Ref game_first{};
    oa::test::Ref game_last{};
    uint8_t info_colour{};
    uint8_t info_other{};
    oa::test::Ref root{};
    uint32_t frequency_api{};
    uint32_t counter_api{};
    /// Index into ping_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into ping_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum PingCalled : uint8_t {
    ping_calls_tick,
    ping_calls_frequency,
    ping_calls_counter,
    ping_calls_send,
    ping_calls_colour
};

inline const auto& ping_cases = reference_file.cases<PingCase, 4>("ping");
inline const auto& ping_changes = reference_file.changes<5>("ping");
inline const auto& ping_calls = reference_file.calls<PingCalled, 3, 18>("ping");

constexpr std::string_view ping_events[] = {"tick", "frequency", "counter", "send", "colour"};
// Bytes handed to the send calls, in case order.
const std::vector<Packet> ping_packets[] = {
    {},
    {
        {2, 0, 0, 0, 0, 64, 226, 1, 0},
        {2, 0, 0, 0, 0, 64, 226, 1, 0},
    },
    {
        {2, 0, 0, 0, 0, 64, 226, 1, 0},
        {2, 0, 0, 0, 0, 64, 226, 1, 0},
    },
    {},
};

enum ReadAimBuffer : int8_t { read_aim_game, read_aim_units, read_aim_packet };

struct ReadAimCase {
    oa::test::Ref data{};
    oa::test::Ref game_first{};
    oa::test::Ref game_last{};
    uint32_t units_flags{};
    uint32_t units_script{};
    uint32_t units_zero{};
    uint32_t units_spare{};
    uint8_t packet_type{};
    uint16_t packet_slot{};
    uint8_t packet_values[3]{};
    oa::test::Ref root{};
    /// Index into read_aim_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ReadAimCalled : uint8_t { read_aim_calls_invoke };

inline const auto& read_aim_cases = reference_file.cases<ReadAimCase, 4>("read_aim");
inline const auto& read_aim_calls = reference_file.calls<ReadAimCalled, 9, 1>("read_aim");

constexpr std::string_view read_aim_events[] = {"invoke"};

enum ReadFireBuffer : int8_t { read_fire_game, read_fire_units, read_fire_packet };

struct ReadFireCase {
    oa::test::Ref data{};
    oa::test::Ref game_first{};
    oa::test::Ref game_last{};
    uint32_t units_flags{};
    uint32_t units_script{};
    uint32_t units_zero{};
    uint32_t units_spare{};
    uint8_t packet_type{};
    uint16_t packet_slot{};
    uint8_t packet_values{};
    oa::test::Ref root{};
    /// Index into read_fire_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ReadFireCalled : uint8_t { read_fire_calls_invoke };

inline const auto& read_fire_cases = reference_file.cases<ReadFireCase, 4>("read_fire");
inline const auto& read_fire_calls = reference_file.calls<ReadFireCalled, 9, 1>("read_fire");

constexpr std::string_view read_fire_events[] = {"invoke"};

enum ReadPingBuffer : int8_t { read_ping_game, read_ping_packet };

struct ReadPingCase {
    uint32_t sender{};
    oa::test::Ref data{};
    uint32_t game_sender{};
    uint32_t game_dest{};
    uint8_t packet_type{};
    uint32_t packet_id{};
    uint32_t packet_time{};
    oa::test::Ref root{};
    uint32_t frequency_api{};
    uint32_t counter_api{};
    /// Index into read_ping_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into read_ping_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ReadPingCalled : uint8_t {
    read_ping_calls_echo,
    read_ping_calls_frequency,
    read_ping_calls_counter
};

inline const auto& read_ping_cases = reference_file.cases<ReadPingCase, 5>("read_ping");
inline const auto& read_ping_changes = reference_file.changes<8>("read_ping");
inline const auto& read_ping_calls = reference_file.calls<ReadPingCalled, 4, 5>("read_ping");

constexpr std::string_view read_ping_events[] = {"echo", "frequency", "counter"};
// Bytes handed to the send calls, in case order.
const std::vector<Packet> read_ping_packets[] = {
    {
        {2, 87, 0, 0, 0, 65, 1, 0, 0},
    },
    {},
    {},
    {},
    {},
};

enum RejectBuffer : int8_t { reject_game, reject_info, reject_packet };

struct RejectCase {
    uint32_t id{};
    uint8_t reason{};
    oa::test::Ref game_packet{};
    uint8_t game_status{};
    uint8_t game_block{};
    oa::test::Ref game_info{};
    uint8_t info_role{};
    oa::test::Ref root{};
    uint32_t result{};
    /// Index into reject_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into reject_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum RejectCalled : uint8_t { reject_calls_drop, reject_calls_broadcast };

inline const auto& reject_cases = reference_file.cases<RejectCase, 7>("reject");
inline const auto& reject_changes = reference_file.changes<31>("reject");
inline const auto& reject_calls = reference_file.calls<RejectCalled, 3, 17>("reject");

constexpr std::string_view reject_events[] = {"drop", "broadcast"};
// Bytes handed to the send calls, in case order.
const std::vector<Packet> reject_packets[] = {
    {
        {25, 12, 0, 0, 0, 6},
        {25, 27, 0, 0, 0, 6},
    },
    {
        {25, 27, 0, 0, 0, 6},
    },
    {
        {25, 42, 0, 0, 0, 6},
    },
    {
        {25, 42, 0, 0, 0, 6},
    },
    {},
    {},
    {
        {25, 12, 0, 0, 0, 6},
        {25, 27, 0, 0, 0, 6},
        {25, 42, 0, 0, 0, 6},
    },
};

enum ScriptBuffer : int8_t { script_game, script_unit };

struct ScriptCase {
    oa::test::Ref subject{};
    int16_t function{};
    uint8_t count{};
    uint32_t arg0{};
    uint32_t arg1{};
    uint32_t arg2{};
    uint32_t arg3{};
    uint8_t game_enabled{};
    uint32_t game_occupied{};
    uint32_t game_id{};
    uint8_t game_status{};
    uint16_t unit_slot{};
    oa::test::Ref unit_seat{};
    uint32_t unit_flags{};
    oa::test::Ref root{};
    uint32_t result{};
    /// Index into script_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ScriptCalled : uint8_t { script_calls_broadcast };

inline const auto& script_cases = reference_file.cases<ScriptCase, 2>("script");
inline const auto& script_calls = reference_file.calls<ScriptCalled, 3, 1>("script");

constexpr std::string_view script_events[] = {"broadcast"};
// Bytes handed to the send calls, in case order.
const std::vector<Packet> script_packets[] = {
    {},
    {
        {14,  173, 195, 15,  255, 2,   120, 86, 52, 18, 85,
         102, 119, 136, 239, 205, 171, 152, 52, 18, 50, 84},
    },
};

enum SpawnBuffer : int8_t { spawn_game, spawn_unit };

struct SpawnCase {
    oa::test::Ref subject{};
    uint8_t game_enabled{};
    uint32_t game_occupied{};
    uint32_t game_id{};
    uint8_t game_status{};
    uint16_t unit_slot{};
    oa::test::Ref unit_seat{};
    uint32_t unit_flags{};
    uint16_t unit_kind{};
    int32_t unit_position[3]{};
    uint16_t unit_angles[3]{};
    int32_t unit_speed{};
    oa::test::Ref root{};
    /// Index into spawn_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SpawnCalled : uint8_t { spawn_calls_broadcast };

inline const auto& spawn_cases = reference_file.cases<SpawnCase, 2>("spawn");
inline const auto& spawn_calls = reference_file.calls<SpawnCalled, 3, 2>("spawn");

constexpr std::string_view spawn_events[] = {"broadcast"};
// Bytes handed to the send calls, in case order.
const std::vector<Packet> spawn_packets[] = {
    {
        {6, 181, 164, 173, 195, 178, 158, 67, 255, 68,  51,  34, 17, 201, 170, 13,
         0, 52,  18,  120, 86,  220, 254, 43, 73,  249, 255, 1,  0,  0,   0},
    },
    {
        {6, 181, 164, 173, 195, 178, 158, 67, 255, 68,  51,  34, 17, 201, 170, 13,
         0, 52,  18,  120, 86,  220, 254, 43, 73,  249, 255, 2,  0,  0,   0},
    },
};

struct Event {
    std::string_view name{};
    std::vector<uint32_t> words{};
    bool operator==(const Event&) const = default;
};

/// Keep the call arguments and the bytes as they were at the instant of sending.
struct Fixture {
    KingdomsGame game{};
    KingdomsNetSession network{};
    KingdomsPlayerInfo info[11]{};
    KingdomsPlayerPool pool{};
    KingdomsUnit units[4]{};
    sim::movement::CarryLinks links{};
    sim::core::pool::DeathHooks death{};
    sim::orders::IssueOrderHooks activity{};
    sim::combat::ShotEnv shots{};
    uint32_t join_result{};
    std::array<uint8_t, 21> join_data{};
    sim::core::units::UnitEnv world{};
    sim::core::units::MissionHeader mission{};
    std::array<uint8_t, 299> packet{};
    Session session{game, network, world, info, packet};
    std::vector<Event> events{};
    std::vector<Packet> packets{};
    std::string line{};
    std::string script_name{};
    size_t length{};
    uint32_t available{};
    uint32_t ticks{};
    uint32_t send_result = 1;

    uint32_t seat(const KingdomsPlayer& p) const {
        return static_cast<uint32_t>(
            offsetof(KingdomsGame, players) + sizeof(KingdomsPlayer) * (&p - game.players)
        );
    }

    uint32_t unit(const KingdomsUnit& u) const {
        return static_cast<uint32_t>(sizeof(KingdomsUnit) * (&u - units));
    }

    static Fixture& get(void* c) { return *static_cast<Fixture*>(c); }

    void log(std::string_view name, std::initializer_list<uint32_t> words = {}) {
        events.push_back({name, words});
    }

    void player(unsigned i, uint8_t status, uint32_t id, uint32_t occupied = 1) {
        auto& p = game.players[i];
        p.occupied = occupied;
        p.index = static_cast<uint8_t>(i);
        p.status = status;
        p.directplay_id = id;
    }

    void setup_role(unsigned i, uint8_t role) {
        KingdomsNetPlayerSetup data{};
        data.role = role;
        info[i] = std::bit_cast<KingdomsPlayerInfo>(data);
    }

    Fixture() {
        world.calls.context = this;
        links.context = this;
        death.context = this;
        activity.context = this;
        world.footprint.context = this;
        world.shots = &shots;
        world.activity = &activity;
        session.death = &death;
        links.game = &game;
        links.units = units;
        session.links = &links;
        world.units = units;
        world.unit_count = 3;
        world.game = &game;
        world.mission = &mission;
        world.pools = &pool;
        world.pool_count = 1;
        auto& h = session.hooks;
        h.context = this;
        h.receive =
            [](void* c, std::span<uint8_t>, KingdomsNetSession&, SessionNotice& notice) -> size_t {
            notice.join_data = get(c).join_data;
            notice.name = "*";
            notice.setup = &get(c).info[0];
            auto& f = get(c);
            f.log("receive");
            if (!f.available)
                return 0;
            --f.available;
            return f.length;
        };
        h.broadcast = [](void* c, uint32_t from, Bytes b, Delivery mode) {
            auto& f = get(c);
            f.log(
                mode == Delivery::normal ? "broadcast" : "send",
                {from, 0, static_cast<uint32_t>(b.size())}
            );
            f.packets.emplace_back(b.begin(), b.end());
            return f.send_result;
        };
        h.direct = [](void* c, uint32_t from, uint32_t to, Bytes b, Delivery mode) {
            auto& f = get(c);
            f.log(
                mode == Delivery::normal ? "direct" : "echo",
                {from, to, 0, static_cast<uint32_t>(b.size())}
            );
            f.packets.emplace_back(b.begin(), b.end());
            return f.send_result;
        };
        h.flush = [](void* c, int32_t i) { get(c).log("flush", {static_cast<uint32_t>(i)}); };
        h.tick = [](void* c) {
            auto& f = get(c);
            f.log("tick");
            return f.ticks;
        };
        h.seconds = [](void* c) {
            get(c).log("seconds");
            return 1234567.0 / 10000.0;
        };
        h.drop = [](void* c, uint32_t id) { get(c).log("drop", {id}); };
        h.update = [](void* c, int32_t event, uint8_t audience) {
            get(c).log("update", {static_cast<uint32_t>(event), audience});
        };
        h.colour = [](void* c, KingdomsPlayer& p, int32_t value) {
            get(c).log("colour", {get(c).seat(p), static_cast<uint32_t>(value)});
        };
        h.groups = [](void* c) { get(c).log("groups"); };
        h.timeout = [](void* c) { get(c).log("timeout"); };
        h.notice_text = [](void* c, const KingdomsPlayer& p, bool mismatch) -> std::string_view {
            auto& f = get(c);
            f.log("format", {f.seat(p) + 84, static_cast<uint32_t>(mismatch)});
            return mismatch ? "mismatch" : "left";
        };
        h.chat = [](void* c, std::string_view text, uint8_t channel, uint16_t flags, uint8_t seat) {
            auto& f = get(c);
            f.line = text;
            f.log(
                "chat",
                {text.data() == reinterpret_cast<const char*>(f.packet.data() + 1) ? 1u : 0u,
                 channel,
                 flags,
                 seat}
            );
        };
        h.carry =
            [](const sim::movement::CarryLinks& env, const KingdomsCarryRecord& r, uint32_t play) {
                auto& f = get(env.context);
                OA_CHECK(std::memcmp(f.packet.data(), &r, sizeof r) == 0);
                f.log("carry", {0, play});
            };
        h.kill = [](sim::core::units::UnitEnv&,
                    const sim::core::pool::KillRecord& r,
                    int32_t local,
                    const sim::core::pool::DeathHooks& hooks) {
            auto& f = get(hooks.context);
            OA_CHECK(std::memcmp(f.packet.data(), &r, sizeof r) == 0);
            f.log("death", {0, static_cast<uint32_t>(local)});
        };
        h.activity = [](KingdomsUnit& u,
                        uint32_t mask,
                        uint32_t value,
                        const sim::orders::IssueOrderHooks& hooks) {
            auto& f = get(hooks.context);
            f.log("activity", {f.unit(u), mask, value});
        };
        h.move_unit = [](KingdomsUnit& u,
                         int32_t x,
                         int32_t y,
                         int32_t z,
                         uint32_t occupy,
                         const sim::map::MapWorld&,
                         const sim::map::FootprintHooks& hooks) {
            auto& f = get(hooks.context);
            f.log(
                "move",
                {f.unit(u),
                 static_cast<uint32_t>(x),
                 static_cast<uint32_t>(y),
                 static_cast<uint32_t>(z),
                 occupy}
            );
        };
        h.spawn_unit = [](sim::core::units::UnitEnv& env,
                          uint8_t seat,
                          const sim::core::units::UnitSpawnMessage& message) -> KingdomsUnit* {
            auto& f = get(env.calls.context);
            OA_CHECK(std::memcmp(f.packet.data(), &message, sizeof message) == 0);
            f.log("spawn", {seat, 0});
            return nullptr;
        };
        h.message_lock = [](void* c, bool enter) { get(c).log(enter ? "lock" : "unlock"); };
        h.connection_notice = [](void* c, bool last) { get(c).log(last ? "last" : "notice"); };
        h.hit = [](void* c, const sim::combat::HitRecord& r) {
            auto& f = get(c);
            OA_CHECK(std::memcmp(f.packet.data(), &r, sizeof r) == 0);
            f.log("hit", {0});
        };
        h.rename = [](void* c, KingdomsUnit& u, std::string_view name, int32_t send) {
            auto& f = get(c);
            f.line = name;
            f.log("rename", {f.unit(u), 3, static_cast<uint32_t>(send)});
        };
        h.tile = [](void* c, uint16_t x, uint16_t z, int32_t action) {
            get(c).log("tile", {x, z, static_cast<uint32_t>(action)});
        };
        h.remove_tile = [](void* c, uint16_t x, uint16_t z, int32_t received) {
            get(c).log("remove", {x, z, static_cast<uint32_t>(received)});
        };
        h.script = [](void* c,
                      oa_ref32 script,
                      int32_t fn,
                      oa_ref32 callback,
                      int32_t now,
                      uint8_t count,
                      std::array<uint32_t, 4> args) {
            get(c).log(
                "script",
                {script,
                 static_cast<uint32_t>(fn),
                 callback,
                 static_cast<uint32_t>(now),
                 count,
                 args[0],
                 args[1],
                 args[2],
                 args[3]}
            );
        };
        session.scripts.context = this;
        session.scripts.start_named_script = [](void* c,
                                                oa_ref32 script,
                                                const char* name,
                                                oa_ref32 callback,
                                                int32_t now,
                                                int32_t count,
                                                int32_t a,
                                                int32_t b,
                                                int32_t d,
                                                int32_t e) -> int32_t {
            auto& f = get(c);
            f.script_name = name;
            f.log(
                "invoke",
                {script,
                 0,
                 callback,
                 static_cast<uint32_t>(now),
                 static_cast<uint32_t>(count),
                 static_cast<uint32_t>(a),
                 static_cast<uint32_t>(b),
                 static_cast<uint32_t>(d),
                 static_cast<uint32_t>(e)}
            );
            return 1;
        };
        h.builder = [](void* c, KingdomsUnit* source, KingdomsUnit& u, int32_t received) {
            auto& f = get(c);
            f.log(
                "link", {source ? f.unit(*source) : 0, f.unit(u), static_cast<uint32_t>(received)}
            );
        };
        h.convert = [](void* c, KingdomsUnit& u, KingdomsPlayer& p, Bytes b) {
            auto& f = get(c);
            OA_CHECK(b.data() == f.packet.data());
            f.log("convert", {f.unit(u), f.seat(p), 0});
        };
        h.team = [](void* c, KingdomsPlayer& p, uint8_t sender, uint8_t value) {
            get(c).log("team", {get(c).seat(p), sender, value});
        };
        h.speed = [](void* c, uint8_t speed, int32_t send) {
            get(c).log("speed", {speed, static_cast<uint32_t>(send)});
        };
        h.free_group = [](void*) -> uint8_t { return 1; };
        h.alliance_sound = [](void* c, int32_t priority, int32_t pan, int32_t volume) {
            get(c).log(
                "sound",
                {0,
                 static_cast<uint32_t>(priority),
                 static_cast<uint32_t>(pan),
                 static_cast<uint32_t>(volume)}
            );
        };
        h.placement = [](void* c, Bytes b, KingdomsPlayer& p) {
            auto& f = get(c);
            OA_CHECK(b.data() == f.packet.data());
            f.log("placement", {0, f.seat(p)});
        };
        h.share = [](void* c, uint8_t from, uint8_t to, float amount, uint8_t hops) {
            get(c).log("share", {from, to, std::bit_cast<uint32_t>(amount), hops});
        };
        h.finish = [](void* c, uint8_t seat, bool lost) {
            get(c).log(lost ? "lose" : "win", {seat});
        };
        h.state = [](void* c, KingdomsPlayer& p, Bytes b) {
            auto& f = get(c);
            OA_CHECK(b.data() == f.packet.data());
            f.log("state", {f.seat(p), 0});
        };
        h.names = [](void* c, Bytes b, uint8_t sender) {
            auto& f = get(c);
            OA_CHECK(b.data() == f.packet.data());
            f.log("names", {0, sender});
        };
        h.file = [](void* c, Bytes b, uint8_t sender) {
            auto& f = get(c);
            OA_CHECK(b.data() == f.packet.data());
            f.log("file", {0, sender});
        };
        h.version = [](void* c) {
            get(c).log("version");
            return 0;
        };
        h.join = [](void* c, uint32_t id) -> uint32_t {
            get(c).log("join", {id});
            return get(c).join_result;
        };
        h.set_status = [](void* c, KingdomsPlayer& p, uint8_t status) {
            auto& f = get(c);
            p.status = status;
            auto& info = f.info[p.index];
            auto setup = std::bit_cast<KingdomsNetPlayerSetup>(info);
            if (status != 3)
                setup.role = status;
            info = std::bit_cast<KingdomsPlayerInfo>(setup);
        };
        h.refresh = [](void* c) { get(c).log("refresh"); };
        h.create_seat = [](void* c, KingdomsPlayer&) { get(c).log("create", {0}); };
        h.destroy_seat = [](void* c, KingdomsPlayer&) { get(c).log("destroy", {0}); };
    }
};

/// Compare every byte, including the bytes that must stay unchanged.
struct Snapshot {
    std::vector<Bytes> actual{};
    std::vector<Packet> expected{};

    template <class T>
    void add(const T& data) {
        const auto* p = reinterpret_cast<const uint8_t*>(&data);
        actual.emplace_back(p, sizeof data);
        expected.emplace_back(p, p + sizeof data);
    }

    template <class Case, class Change>
    void check(const Case& r, const Change* changes, int paired = -1) {
        for (uint32_t i = 0; i < r.change_count; ++i) {
            const auto& d = changes[r.first_change + i];
            size_t at = d.offset;
            // The two adjacent setup blocks in these cases belong to seats zero and nine.
            if (d.buffer == paired && at >= 156)
                at += 8 * 156;
            expected.at(d.buffer).at(at) = d.value;
        }
        for (size_t i = 0; i < actual.size(); ++i) {
            auto diff = std::mismatch(actual[i].begin(), actual[i].end(), expected[i].begin());
            if (diff.first != actual[i].end())
                std::fprintf(
                    stderr,
                    "buffer %zu byte %td got %u expected %u\n",
                    i,
                    diff.first - actual[i].begin(),
                    *diff.first,
                    *diff.second
                );
            OA_CHECK(diff.first == actual[i].end());
        }
    }
};

/// Compare the order of match operations and all argument words. The platform
/// clock supplies a single seconds sample for each frequency and counter pair.
template <class Case, class Call>
void check_calls(
    const Fixture& f, const Case& r, const Call* calls, const std::string_view* events
) {
    std::vector<Event> expected;
    for (uint32_t i = 0; i < r.call_count; ++i) {
        const auto& call = calls[r.first_call + i];
        const auto name = events[call.called];
        if (name == "copy") {
            OA_CHECK(call.arguments[2].offset == 298);
            continue;
        }
        if (name == "frequency") {
            expected.push_back({"seconds", {}});
            continue;
        }
        if (name == "counter" || name == "lock_object")
            continue;
        if (name == "allocate") {
            OA_CHECK(call.arguments[0].offset == 171);
            const bool last =
                i + 1 < r.call_count && events[calls[r.first_call + i + 1].called] == "allocate";
            expected.push_back({last ? "last" : "notice", {}});
            continue;
        }
        if (name == "localize")
            continue;
        if (name == "format") {
            expected.push_back(
                {"format",
                 {static_cast<uint32_t>(call.arguments[2].offset),
                  call.arguments[1].buffer == -3 ? 1u : 0u}}
            );
            continue;
        }
        Event event{name, {}};
        for (unsigned j = 0; j < call.argument_count; ++j)
            event.words.push_back(static_cast<uint32_t>(call.arguments[j].offset));
        expected.push_back(event);
    }
    if (f.events != expected) {
        for (auto& e : f.events)
            std::fprintf(stderr, " got %.*s", static_cast<int>(e.name.size()), e.name.data());
        for (auto& e : expected)
            std::fprintf(stderr, " expected %.*s", static_cast<int>(e.name.size()), e.name.data());
        std::fprintf(stderr, "\n");
    }
    OA_CHECK(f.events == expected);
}

template <class R>
KingdomsUnit& prepare_sender(Fixture& f, const R& r) {
    f.game.send_enable = r.game_enabled;
    const auto i = static_cast<unsigned>((r.unit_seat.offset - 9220) / 272);
    f.player(i, r.game_status, r.game_id, r.game_occupied);
    auto& u = f.units[1];
    u.seat = i + 1;
    u.slot_index = r.unit_slot;
    u.flags = r.unit_flags;
    return u;
}

void test_combat() {
    for (auto& r : aim_cases) {
        Fixture f;
        auto& u = prepare_sender(f, r);
        net_send_aim(f.session, u, r.heading, r.pitch, r.piece);
        check_calls(f, r, aim_calls, aim_events);
        OA_CHECK(f.packets == aim_packets[&r - aim_cases]);
    }
    for (auto& r : fire_cases) {
        Fixture f;
        auto& u = prepare_sender(f, r);
        net_send_fire(f.session, u, r.piece);
        check_calls(f, r, fire_calls, fire_events);
        OA_CHECK(f.packets == fire_packets[&r - fire_cases]);
    }
    for (auto& r : spawn_cases) {
        Fixture f;
        auto& u = prepare_sender(f, r);
        u.type_index = r.unit_kind;
        u.pos_x = r.unit_position[0];
        u.pos_y = r.unit_position[1];
        u.pos_z = r.unit_position[2];
        u.bank = r.unit_angles[0];
        u.heading = r.unit_angles[1];
        u.pitch = r.unit_angles[2];
        u.speed_limit = r.unit_speed;
        net_send_unit_spawn(f.session, u);
        check_calls(f, r, spawn_calls, spawn_events);
        OA_CHECK(f.packets == spawn_packets[&r - spawn_cases]);
    }
    for (auto& r : link_cases) {
        Fixture f;
        auto& u = prepare_sender(f, r);
        f.units[2].slot_index = r.target_slot;
        net_send_build_complete(f.session, u, f.units[2]);
        check_calls(f, r, link_calls, link_events);
        OA_CHECK(f.packets == link_packets[&r - link_cases]);
    }
    for (auto& r : script_cases) {
        Fixture f;
        auto& u = prepare_sender(f, r);
        OA_CHECK(
            net_send_script_call(
                f.session, u, r.function, r.count, {r.arg0, r.arg1, r.arg2, r.arg3}
            ) == r.result
        );
        check_calls(f, r, script_calls, script_events);
        OA_CHECK(f.packets == script_packets[&r - script_cases]);
    }
    for (auto& r : read_aim_cases) {
        Fixture f;
        f.units[2].flags = r.units_flags;
        f.units[2].script = r.units_script;
        f.units[0].flags = r.units_zero;
        f.units[3].flags = r.units_spare;
        const uint8_t packet[] = {
            r.packet_type,
            static_cast<uint8_t>(r.packet_slot),
            static_cast<uint8_t>(r.packet_slot >> 8),
            r.packet_values[0],
            r.packet_values[1],
            r.packet_values[2]
        };
        net_handle_aim(f.session, packet);
        check_calls(f, r, read_aim_calls, read_aim_events);
        if (r.call_count)
            OA_CHECK(f.script_name == "AimWeapon");
    }
    for (auto& r : read_fire_cases) {
        Fixture f;
        f.units[2].flags = r.units_flags;
        f.units[2].script = r.units_script;
        f.units[0].flags = r.units_zero;
        f.units[3].flags = r.units_spare;
        const uint8_t packet[] = {
            r.packet_type,
            static_cast<uint8_t>(r.packet_slot),
            static_cast<uint8_t>(r.packet_slot >> 8),
            r.packet_values
        };
        net_handle_fire(f.session, packet);
        check_calls(f, r, read_fire_calls, read_fire_events);
        if (r.call_count)
            OA_CHECK(f.script_name == "FireWeapon");
    }
}

void test_seats() {
    for (auto& r : host_cases) {
        Fixture f;
        f.player(0, r.game_x, r.game_a);
        f.player(9, r.game_y, r.game_b);
        f.player(5, 2, 0xffffffff);
        f.player(4, 1, 0xfffffffe, 0);
        Snapshot before;
        before.add(f.game);
        before.add(f.info);
        sim_designate_highest_slot(f.session);
        before.check(r, host_changes, host_info);
    }
    for (auto& r : alliance_cases) {
        Fixture f;
        f.session.packet = std::span(f.packet).first(10);
        f.session.queued = r.queued != 0;
        f.send_result = static_cast<uint32_t>(alliance_calls[r.first_call].result.offset);
        Snapshot before;
        before.add(f.game);
        before.add(f.packet);
        OA_CHECK(net_send_alliance(f.session, r.first, r.second, r.value) == r.result);
        before.check(r, alliance_changes);
        check_calls(f, r, alliance_calls, alliance_events);
        OA_CHECK(f.packets == alliance_packets[&r - alliance_cases]);
    }
    for (auto& r : apply_cases) {
        Fixture f;
        f.player(0, r.game_a, 12, r.game_occupied);
        f.player(9, r.game_b, 42, r.game_other);
        f.game.players[9].index = r.game_idx;
        f.setup_role(9, r.info_role);
        f.mission.kind = static_cast<int32_t>(r.mission_mode);
        Snapshot before;
        before.add(f.game);
        before.add(f.info);
        before.add(f.mission);
        before.add(f.packet);
        OA_CHECK(net_apply_alliance(f.session, r.first, r.second, r.value) == r.result);
        before.check(r, apply_changes);
        check_calls(f, r, apply_calls, apply_events);
        OA_CHECK(f.packets == apply_packets[&r - apply_cases]);
    }
    for (auto& r : disconnect_cases) {
        Fixture f;
        f.player(0, 1, 12);
        f.player(9, 3, 42);
        f.game.loaded_gate = r.game_gate;
        Snapshot before;
        before.add(f.game);
        before.add(f.packet);
        OA_CHECK(net_send_disconnect(f.session, r.id) == r.result);
        before.check(r, disconnect_changes);
        check_calls(f, r, disconnect_calls, disconnect_events);
        OA_CHECK(f.packets == disconnect_packets[&r - disconnect_cases]);
    }
    for (auto& r : reject_cases) {
        Fixture f;
        f.player(0, 1, 12);
        f.player(9, r.game_status, 42);
        f.player(3, 2, 27);
        f.player(4, 3, 28);
        f.game.players[9].group = 7;
        f.game.players[4].group = 7;
        f.game.players[9].send_block = r.game_block;
        f.setup_role(9, r.info_role);
        Snapshot before;
        before.add(f.game);
        before.add(f.info);
        before.add(f.packet);
        OA_CHECK(net_send_reject(f.session, r.id, r.reason) == r.result);
        before.check(r, reject_changes);
        check_calls(f, r, reject_calls, reject_events);
        OA_CHECK(f.packets == reject_packets[&r - reject_cases]);
    }
    const std::string lines[] = {"Hello", "", std::string(300, 'z')};
    for (auto& r : chat_cases) {
        Fixture f;
        f.player(0, 1, 12);
        f.player(9, 3, 42);
        f.packet.fill(0xa5);
        Snapshot before;
        before.add(f.game);
        before.add(f.packet);
        net_send_chat(f.session, f.game.players[9], lines[&r - chat_cases]);
        before.check(r, chat_changes);
        check_calls(f, r, chat_calls, chat_events);
        OA_CHECK(f.packets == chat_packets[&r - chat_cases]);
    }
}

void test_clocks() {
    for (auto& r : ping_cases) {
        Fixture f;
        f.player(0, 1, 12);
        f.player(1, 3, 13);
        f.player(2, 2, 14, 0);
        f.player(9, 2, 42);
        f.player(10, 1, 27);
        f.game.ping_stamp = r.game_stamp;
        f.info[0].colour = r.info_colour;
        f.info[9].colour = r.info_other;
        f.ticks = static_cast<uint32_t>(ping_calls[r.first_call].result.offset);
        Snapshot before;
        before.add(f.game);
        before.add(f.info);
        net_send_ping(f.session);
        before.check(r, ping_changes, ping_info);
        check_calls(f, r, ping_calls, ping_events);
        OA_CHECK(f.packets == ping_packets[&r - ping_cases]);
    }
    for (auto& r : read_ping_cases) {
        Fixture f;
        f.player(0, 1, 12);
        f.player(3, 3, 87);
        f.player(9, 2, 42);
        f.network.receive_from = r.game_sender;
        f.network.receive_to = r.game_dest;
        f.packet[0] = r.packet_type;
        for (unsigned i = 0; i < 4; ++i) {
            f.packet[1 + i] = static_cast<uint8_t>(r.packet_id >> (8 * i));
            f.packet[5 + i] = static_cast<uint8_t>(r.packet_time >> (8 * i));
        }
        Snapshot before;
        before.add(f.game);
        before.add(f.packet);
        net_handle_ping(f.session, r.sender, std::span(f.packet).first(9));
        before.check(r, read_ping_changes);
        check_calls(f, r, read_ping_calls, read_ping_events);
        OA_CHECK(f.packets == read_ping_packets[&r - read_ping_cases]);
    }
}

void test_dispatch() {
    constexpr uint16_t lengths[] = {0, 0,  9, 3,  0,  299, 31, 7, 9, 11, 35, 14, 6,  8, 22,  6,
                                    4, 4,  5, 21, 1,  2,   2,  2, 3, 6,  5,  9,  51, 5, 157, 10,
                                    6, 10, 5, 17, 26, 3,   3,  5, 6, 15, 2,  0,  3,  3, 4};
    for (auto& r : dispatch_cases) {
        Fixture f;
        f.game.send_enable = r.game_enabled;
        f.game.loaded_gate = r.game_gate;
        f.game.match_phase = static_cast<int32_t>(r.game_phase);
        f.player(0, 1, 12);
        f.player(9, r.game_status, 42);
        f.game.players[0].group = r.game_group;
        f.game.players[9].group = 5;
        f.game.players[9].index = r.game_idx;
        f.game.players[9].load_flag = 0xabcf;
        for (int i : {0, 9, 10})
            f.game.players[i].records_applied = 31;
        f.game.pause_bit = 0xabcb;
        f.game.link_flags = (r.packet_data[0] == 26 && r.game_phase == 1) ? 4 : 5;
        f.info[0].flags = r.info_option;
        f.info[9].host = r.info_remote_host;
        f.info[0].host = r.info_host;
        f.info[0].flags_hi = r.info_flags;
        f.units[2].flags = r.units_flags;
        f.units[2].script = r.units_script;
        f.pool.level = std::bit_cast<float>(r.pool_level);
        f.pool.cap = std::bit_cast<float>(r.pool_cap);
        f.pool.total = std::bit_cast<double>(r.pool_total);
        f.network.receive_from = r.game_source;
        f.network.receive_to = r.game_dest;
        f.session.queued = r.queued != 0;
        f.session.counter = r.counter;
        f.ticks = 321;
        std::copy_n(r.packet_data, 12, f.packet.begin());
        const auto type = f.packet[0];
        f.length = r.game_source ? lengths[type] : 84;
        if (type == 6)
            for (uint8_t i = 12; i < 31; ++i)
                f.packet[i] = i;
        if (type == 14) {
            f.packet[14] = 7;
        }
        if (type == 41 && f.packet[1] == 2) {
            f.packet[12] = 12;
            f.packet[13] = 13;
            f.packet[14] = 14;
        }
        if (!r.game_source && type == 3 && r.game_phase == 1)
            f.join_result = 1;
        if (!r.game_source && type == 1)
            f.length = 4;
        if (r.packet_join.buffer == dispatch_info)
            f.packet[20] = 21;
        if (type == 33 && f.packet[5] == 67) {
            f.player(1, 4, 67);
            f.game.players[1].index = 10;
        }
        if (type == 28) {
            f.packet[46] = 12;
            f.packet[50] = 171;
        }
        if (!r.game_source && type == 4)
            f.packet[83] = 170;
        f.available = 1;
        if (type == 38 && f.packet[1] == 52)
            f.available = 2;
        std::memcpy(f.game.session, &f.network, sizeof f.network);
        Snapshot before;
        before.add(f.game);
        before.add(f.packet);
        before.add(f.info);
        before.add(f.pool);
        before.add(f.units);
        const auto result = net_dispatch_records(f.session);
        OA_CHECK(result == r.result);
        OA_CHECK(f.session.malformed == 0);
        OA_CHECK(f.session.counter == (r.counter_written ? r.counter_after : r.counter));
        std::memcpy(f.game.session, &f.network, sizeof f.network);
        before.check(r, dispatch_changes, dispatch_info);
        check_calls(f, r, dispatch_calls, dispatch_events);
        OA_CHECK(f.packets == dispatch_packets[&r - dispatch_cases]);
        if (type == 5 && r.game_source && r.game_dest == 12)
            OA_CHECK(f.line == "AB");
        if (type == 35)
            OA_CHECK(f.line == "mismatch");
        if (type == 26)
            OA_CHECK(f.line == "left");
        if (type == 10 && f.packet[1] == 2)
            OA_CHECK(f.line == "A");
    }
}

void test_truncated() {
    Fixture f;
    f.game.send_enable = 1;
    f.player(0, 1, 12);
    f.player(9, 3, 42);
    f.network.receive_from = 42;
    f.network.receive_to = 12;
    net_handle_aim(f.session, {});
    net_handle_fire(f.session, {});
    net_handle_ping(f.session, 42, {});
    OA_CHECK(f.session.malformed == 3);
    for (unsigned length : {1, 2, 3, 4, 300}) {
        f.available = 1;
        f.length = length;
        f.packet[0] = 44;
        f.packet[1] = 5;
        OA_CHECK(net_dispatch_records(f.session) == 1);
    }
    OA_CHECK(f.session.malformed == 8);
    net_handle_aim(f.session, std::span(f.packet).first(6));
    f.packet[0] = 15;
    net_handle_aim(f.session, std::span(f.packet).first(5));
    f.network.receive_from = 0;
    f.packet[0] = 2;
    f.packet[1] = 1;
    f.available = 1;
    f.length = 12;
    OA_CHECK(net_dispatch_records(f.session) == 1);
    OA_CHECK(f.session.malformed == 11);
    f.network.receive_from = 42;
    for (uint8_t type : std::array<uint8_t, 4>{0, 1, 47, 255}) {
        f.available = 1;
        f.length = 4;
        f.packet[0] = type;
        OA_CHECK(net_dispatch_records(f.session) == 1);
    }
    OA_CHECK(f.session.malformed == 15);
    f.packet[0] = 46;
    f.packet[1] = 3;
    f.packet[2] = 0;
    f.available = 1;
    f.length = 3;
    OA_CHECK(net_dispatch_records(f.session) == 1);
    OA_CHECK(f.session.malformed == 16);
    OA_CHECK(f.game.players[9].records_applied == 0);
    OA_CHECK(f.packets.empty());
}

/// Whatever a player sends, a record is applied or counted as malformed: every type at every
/// length up to a little over its own, with small, large and mixed values.
void test_any_record() {
    constexpr int32_t phases[] = {1, 2, 3};
    constexpr uint32_t most_extra = 3;
    uint32_t mixed = 1;
    for (unsigned type = 0; type < 256; ++type) {
        const auto layout = kingdoms_record_layout();
        const uint32_t own = type < std::size(layout.length) ? layout.length[type] : 0;
        for (uint32_t length = 1; length <= own + most_extra; ++length) {
            for (const auto phase : phases) {
                for (int fill = 0; fill < 4; ++fill) {
                    Fixture f;
                    f.game.send_enable = 1;
                    f.game.match_phase = phase;
                    f.player(0, 1, 12);
                    f.player(3, 2, 27);
                    f.player(9, 3, 42);
                    f.network.receive_from = 42;
                    f.network.receive_to = fill % 2 ? 27 : 12;
                    f.game.players[3].unit_limit = 1;
                    f.units[2].flags = OA_KINGDOMS_UNIT_ALIVE;
                    for (uint32_t i = 1; i < length && i < f.packet.size(); ++i) {
                        mixed = mixed * 1664525u + 1013904223u;
                        f.packet[i] = fill == 0   ? 0
                                      : fill == 1 ? 0xff
                                                  : static_cast<uint8_t>(mixed >> 24);
                    }
                    f.packet[0] = static_cast<uint8_t>(type);
                    // A record that carries its own length is well formed only with the right one.
                    if (type >= 0x2c && type <= 0x2e && length > 2) {
                        f.packet[1] = static_cast<uint8_t>(length);
                        f.packet[2] = static_cast<uint8_t>(length >> 8);
                    }
                    f.session.hooks.damage =
                        [](void*, const sim::map::MapPlot*, uint16_t, uint16_t, uint16_t, uint8_t) {
                        };
                    f.available = 1;
                    f.length = length;
                    OA_CHECK(net_dispatch_records(f.session) == 1);
                    const bool whole = own && (length == own || (type >= 0x2c && length > own));
                    OA_CHECK(whole || f.session.malformed == 1);
                }
            }
        }
    }
}

/// Mana for a seat without a pool of its own is refused.
void test_share_without_pool() {
    Fixture f;
    f.game.send_enable = 1;
    f.game.match_phase = 3;
    f.player(0, 1, 12);
    f.player(3, 2, 27);
    f.player(9, 3, 42);
    f.game.players[3].unit_limit = 1;
    f.network.receive_from = 42;
    f.network.receive_to = 27;
    const auto before = f.pool;
    f.packet[0] = 0x28;
    f.available = 1;
    f.length = sizeof(wire::ManaMessage);
    OA_CHECK(net_dispatch_records(f.session) == 1);
    OA_CHECK(f.session.malformed == 1);
    OA_CHECK(std::memcmp(&before, &f.pool, sizeof before) == 0);
}
} // namespace

int main() {
    test_any_record();
    test_share_without_pool();
    test_combat();
    test_seats();
    test_clocks();
    test_dispatch();
    test_truncated();
    return oa::test::check_exit_status();
}
