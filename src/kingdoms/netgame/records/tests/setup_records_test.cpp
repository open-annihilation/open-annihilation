// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Seat lookups, machine groups, per-peer setup checksums and packed ground paths.
#include "oa/kingdoms/netgame/records.hpp"

#include "oa/kingdoms/sim/core/seats.hpp"
#include "oa/kingdoms/sim/orders/squad_slots.hpp"
#include "oa/netgame/match_records/seats.hpp"
#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"

#include <algorithm>
#include <array>
#include <cstring>
#include <memory>
#include <span>
#include <type_traits>
#include <vector>

namespace {
using namespace oa::kingdoms;
using namespace oa::kingdoms::netgame::records;
namespace shared = oa::netgame::match_records;
namespace movement = oa::kingdoms::sim::movement;
namespace orders = oa::kingdoms::sim::orders;
using Seat = KingdomsPlayer;
using Access = sim::core::seats::SeatAccess;

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/netgame/records/tests/cases/setup_records_test.txt"
};

enum MachineBuffer : int8_t { machine_game };

struct MachineCase {
    uint32_t game_used0{};
    uint32_t game_id0{};
    uint8_t game_status0{};
    uint32_t game_used1{};
    uint32_t game_id1{};
    uint8_t game_status1{};
    uint32_t game_used9{};
    uint32_t game_id9{};
    uint8_t game_status9{};
    oa::test::Ref match{};
    uint32_t result{};
};

inline const auto& machine_cases = reference_file.cases<MachineCase, 5>("machine");

enum HumanBuffer : int8_t { human_game };

struct HumanCase {
    uint32_t game_used0{};
    uint32_t game_id0{};
    uint8_t game_status0{};
    uint32_t game_used1{};
    uint32_t game_id1{};
    uint8_t game_status1{};
    uint32_t game_used9{};
    uint32_t game_id9{};
    uint8_t game_status9{};
    oa::test::Ref match{};
    uint32_t result{};
};

inline const auto& human_cases = reference_file.cases<HumanCase, 5>("human");

enum IndexBuffer : int8_t { index_game };

struct IndexCase {
    uint32_t id{};
    uint32_t game_used0{};
    uint32_t game_id0{};
    uint8_t game_status0{};
    uint32_t game_used1{};
    uint32_t game_id1{};
    uint8_t game_status1{};
    uint32_t game_used9{};
    uint32_t game_id9{};
    uint8_t game_status9{};
    oa::test::Ref match{};
    uint8_t result{};
};

inline const auto& index_cases = reference_file.cases<IndexCase, 7>("index");

enum IdentityBuffer : int8_t { identity_game };

struct IdentityCase {
    uint8_t slot{};
    uint32_t game_used0{};
    uint32_t game_id0{};
    uint8_t game_status0{};
    uint32_t game_used1{};
    uint32_t game_id1{};
    uint8_t game_status1{};
    uint32_t game_used9{};
    uint32_t game_id9{};
    uint8_t game_status9{};
    oa::test::Ref match{};
    uint32_t result{};
};

inline const auto& identity_cases = reference_file.cases<IdentityCase, 5>("identity");

enum LookupBuffer : int8_t { lookup_game };

struct LookupCase {
    uint32_t id{};
    uint32_t game_used0{};
    uint32_t game_id0{};
    uint8_t game_status0{};
    uint32_t game_used1{};
    uint32_t game_id1{};
    uint8_t game_status1{};
    uint32_t game_used9{};
    uint32_t game_id9{};
    uint8_t game_status9{};
    oa::test::Ref match{};
    oa::test::Ref result{};
};

inline const auto& lookup_cases = reference_file.cases<LookupCase, 7>("lookup");

enum HostBuffer : int8_t { host_game, host_setup };

struct HostCase {
    uint32_t game_used0{};
    uint32_t game_id0{};
    uint8_t game_status0{};
    uint32_t game_used1{};
    uint32_t game_id1{};
    uint8_t game_status1{};
    uint32_t game_used9{};
    uint32_t game_id9{};
    uint8_t game_status9{};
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
    uint8_t setup_host0{};
    uint8_t setup_host1{};
    uint8_t setup_host2{};
    uint8_t setup_host9{};
    oa::test::Ref match{};
    uint32_t result{};
};

inline const auto& host_cases = reference_file.cases<HostCase, 4>("host");

enum VacancyBuffer : int8_t { vacancy_game };

struct VacancyCase {
    uint32_t game_used0{};
    uint32_t game_id0{};
    uint8_t game_status0{};
    uint32_t game_used1{};
    uint32_t game_id1{};
    uint8_t game_status1{};
    uint32_t game_used9{};
    uint32_t game_id9{};
    uint8_t game_status9{};
    uint32_t game_busy2{};
    uint32_t game_busy3{};
    uint32_t game_busy4{};
    uint32_t game_busy5{};
    uint32_t game_busy6{};
    uint32_t game_busy7{};
    uint32_t game_busy8{};
    oa::test::Ref match{};
    uint32_t result{};
};

inline const auto& vacancy_cases = reference_file.cases<VacancyCase, 5>("vacancy");

enum PathBuffer : int8_t {
    path_nav,
    path_unit,
    path_motion,
    path_definition,
    path_player,
    path_squads,
    path_game,
    path_cursor,
    path_words
};

struct PathCase {
    const char* name{};
    oa::test::Ref navigator{};
    oa::test::Ref writer{};
    oa::test::Ref nav_unit{};
    int16_t nav_points[6]{};
    int32_t nav_count{};
    uint8_t nav_flags{};
    oa::test::Ref unit_motion{};
    int16_t unit_fx{};
    int16_t unit_fz{};
    oa::test::Ref unit_definition{};
    oa::test::Ref unit_seat{};
    uint32_t unit_slot{};
    int16_t motion_heading{};
    uint16_t motion_flags{};
    int16_t definition_depth{};
    uint32_t definition_traits{};
    oa::test::Ref player_squads{};
    uint32_t squads_occupied{};
    int32_t squads_land{};
    int32_t squads_water{};
    uint32_t game_width{};
    uint32_t game_height{};
    uint32_t game_xbits{};
    uint32_t game_zbits{};
    uint32_t cursor_word{};
    uint32_t cursor_bit{};
    uint32_t cursor_capacity{};
    oa::test::Ref cursor_storage{};
    uint32_t words_first{};
    oa::test::Ref match{};
    /// Index into path_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& path_cases = reference_file.cases<PathCase, 14>("path");
inline const auto& path_changes = reference_file.changes<109>("path");

enum GroupsBuffer : int8_t { groups_game, groups_setup };

struct GroupsCase {
    const char* name{};
    uint32_t game_phase{};
    uint8_t game_local{};
    uint8_t game_enable{};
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
    uint32_t game_used0{};
    uint32_t game_id0{};
    uint8_t game_status0{};
    uint32_t game_group0{};
    uint8_t game_index0{};
    uint32_t game_used1{};
    uint32_t game_id1{};
    uint8_t game_status1{};
    uint32_t game_group1{};
    uint8_t game_index1{};
    uint32_t game_used2{};
    uint32_t game_id2{};
    uint8_t game_status2{};
    uint32_t game_group2{};
    uint8_t game_index2{};
    uint32_t game_used9{};
    uint32_t game_id9{};
    uint8_t game_status9{};
    uint32_t game_group9{};
    uint8_t game_index9{};
    uint32_t game_used10{};
    uint32_t game_id10{};
    uint8_t game_status10{};
    uint32_t game_group10{};
    uint8_t game_index10{};
    uint8_t setup_host0{};
    uint8_t setup_host1{};
    uint8_t setup_host2{};
    uint8_t setup_host9{};
    oa::test::Ref match{};
    /// Index into groups_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into groups_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum GroupsCalled : uint8_t { groups_calls_direct };

inline const auto& groups_cases = reference_file.cases<GroupsCase, 14>("groups");
inline const auto& groups_changes = reference_file.changes<4>("groups");
inline const auto& groups_calls = reference_file.calls<GroupsCalled, 4, 20>("groups");

enum UpdatesBuffer : int8_t { updates_game, updates_setup };

struct UpdatesCase {
    const char* name{};
    uint32_t game_phase{};
    uint8_t game_local{};
    uint8_t game_enable{};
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
    uint32_t game_used0{};
    uint32_t game_id0{};
    uint8_t game_status0{};
    uint32_t game_group0{};
    uint8_t game_index0{};
    uint32_t game_used1{};
    uint32_t game_id1{};
    uint8_t game_status1{};
    uint32_t game_group1{};
    uint8_t game_index1{};
    uint32_t game_used2{};
    uint32_t game_id2{};
    uint8_t game_status2{};
    uint32_t game_group2{};
    uint8_t game_index2{};
    uint32_t game_used9{};
    uint32_t game_id9{};
    uint8_t game_status9{};
    uint32_t game_group9{};
    uint8_t game_index9{};
    uint32_t game_used10{};
    uint32_t game_id10{};
    uint8_t game_status10{};
    uint32_t game_group10{};
    uint8_t game_index10{};
    uint32_t game_sum0_0{};
    uint32_t game_sum0_1{};
    uint32_t game_sum0_9{};
    uint32_t game_sum1_0{};
    uint32_t game_sum1_1{};
    uint32_t game_sum1_9{};
    uint32_t game_sum2_0{};
    uint32_t game_sum2_1{};
    uint32_t game_sum2_9{};
    uint32_t game_sum9_0{};
    uint32_t game_sum9_1{};
    uint32_t game_sum9_9{};
    uint8_t setup_host0{};
    uint8_t setup_host1{};
    uint8_t setup_host2{};
    uint8_t setup_host9{};
    uint8_t setup_colour0{};
    uint8_t setup_colour1{};
    uint8_t setup_colour9{};
    uint8_t setup_first{};
    uint8_t setup_last{};
    oa::test::Ref match{};
    /// Index into updates_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into updates_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum UpdatesCalled : uint8_t { updates_calls_direct };

inline const auto& updates_cases = reference_file.cases<UpdatesCase, 12>("updates");
inline const auto& updates_changes = reference_file.changes<46>("updates");
inline const auto& updates_calls = reference_file.calls<UpdatesCalled, 4, 12>("updates");

enum ReplyBuffer : int8_t { reply_game, reply_setup, reply_packet };

struct ReplyCase {
    oa::test::Ref game_packet{};
    uint8_t game_enable{};
    uint32_t game_from{};
    uint32_t game_to{};
    uint32_t game_phase{};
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
    uint32_t game_used1{};
    uint32_t game_id1{};
    uint8_t game_status1{};
    uint32_t game_used9{};
    uint32_t game_id9{};
    uint8_t game_status9{};
    uint8_t game_index1{};
    uint8_t game_index9{};
    uint32_t game_group9{};
    uint8_t setup_host0{};
    uint8_t setup_host1{};
    uint8_t setup_host2{};
    uint8_t setup_host9{};
    uint8_t packet_data[10]{};
    oa::test::Ref match{};
    uint32_t admission{};
    uint32_t result{};
    bool admission_written{};
    uint32_t admission_after{};
    /// Index into reply_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into reply_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ReplyCalled : uint8_t {
    reply_calls_receive,
    reply_calls_tick,
    reply_calls_broadcast,
    reply_calls_groups,
    reply_calls_timeout
};

inline const auto& reply_cases = reference_file.cases<ReplyCase, 2>("reply");
inline const auto& reply_changes = reference_file.changes<4>("reply");
inline const auto& reply_calls = reference_file.calls<ReplyCalled, 3, 12>("reply");

// The directed records in call order, including the type byte.
constexpr uint8_t groups_packet_0[] = {31, 1, 112, 86, 52, 18, 113, 86, 52, 18};
constexpr uint8_t groups_packet_1[] = {31, 1, 113, 86, 52, 18, 255, 255, 255, 255};
constexpr uint8_t groups_packet_2[] = {31, 0, 114, 86, 52, 18, 255, 255, 255, 255};
constexpr uint8_t groups_packet_3[] = {31, 0, 121, 86, 52, 18, 255, 255, 255, 255};
constexpr uint8_t groups_packet_4[] = {31, 0, 113, 86, 52, 18, 255, 255, 255, 255};
constexpr uint8_t groups_packet_5[] = {31, 1, 121, 86, 52, 18, 113, 86, 52, 18};
constexpr std::span<const uint8_t> groups_packets[] = {
    groups_packet_0, groups_packet_1, groups_packet_2, groups_packet_3, groups_packet_2,
    groups_packet_3, groups_packet_1, groups_packet_2, groups_packet_3, groups_packet_3,
    groups_packet_4, groups_packet_5, groups_packet_0, groups_packet_1, groups_packet_2,
    groups_packet_3, groups_packet_0, groups_packet_1, groups_packet_2, groups_packet_3
};
constexpr uint8_t updates_packet_0[] = {
    30, 242, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,  0, 0, 0, 0, 0,
    0,  0,   0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,  0, 0, 0, 0, 0,
    0,  0,   0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,  0, 0, 0, 0, 0,
    0,  0,   0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,  0, 0, 0, 0, 0,
    0,  0,   0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,  0, 0, 0, 0, 0,
    3,  0,   0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 193
};
constexpr uint8_t updates_packet_1[] = {
    30, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0,  0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0,  0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0,  0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0,  0, 0, 0, 0, 0, 0, 9, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0
};
constexpr uint8_t updates_packet_2[] = {
    30, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0,  0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0,  0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0,  0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0,  0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    87, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0
};
constexpr uint8_t updates_packet_3[] = {
    30, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0,  0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0,  0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0,  0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0,  0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0
};
constexpr uint8_t updates_packet_4[] = {31, 1, 113, 86, 52, 18, 255, 255, 255, 255};
constexpr std::span<const uint8_t> updates_packets[] = {
    updates_packet_0,
    updates_packet_0,
    updates_packet_1,
    updates_packet_1,
    updates_packet_2,
    updates_packet_3,
    updates_packet_0,
    updates_packet_1,
    updates_packet_3,
    updates_packet_4,
    updates_packet_0,
    updates_packet_1
};

struct Packet {
    uint32_t from{}, to{};
    std::vector<uint8_t> data;
};

struct Fixture {
    KingdomsGame game{};
    KingdomsNetSession network{};
    sim::core::units::UnitEnv world{};
    KingdomsPlayerInfo info[11]{};
    Session session{game, network, world, info, {}};
    std::vector<Packet> sent;

    Fixture() {
        session.hooks.context = this;
        session.hooks.direct = [](void* context,
                                  uint32_t from,
                                  uint32_t to,
                                  std::span<const uint8_t> data,
                                  Delivery mode) -> uint32_t {
            OA_CHECK(mode == Delivery::normal);
            static_cast<Fixture*>(context)->sent.push_back({from, to, {data.begin(), data.end()}});
            return 1;
        };
    }

    void seat(size_t i, uint32_t used, uint32_t id, uint8_t status) {
        auto& p = game.players[i];
        p.occupied = used;
        p.directplay_id = id;
        p.status = status;
    }

    template <class Case>
    std::span<Seat> seats(const Case& c) {
        seat(0, c.game_used0, c.game_id0, c.game_status0);
        seat(1, c.game_used1, c.game_id1, c.game_status1);
        seat(9, c.game_used9, c.game_id9, c.game_status9);
        return {game.players, 10};
    }

    template <class Case>
    void hosts(const Case& c) {
        info[0].host = c.setup_host0;
        info[1].host = c.setup_host1;
        info[2].host = c.setup_host2;
        info[9].host = c.setup_host9;
    }

    template <class Case>
    void traffic(const Case& c) {
        seats(c);
        hosts(c);
        seat(2, c.game_used2, c.game_id2, c.game_status2);
        seat(10, c.game_used10, c.game_id10, c.game_status10);
        game.send_enable = c.game_enable;
        game.local_seat = c.game_local;
        game.match_phase = static_cast<int32_t>(c.game_phase);
        game.players[0].index = c.game_index0;
        game.players[1].index = c.game_index1;
        game.players[2].index = c.game_index2;
        game.players[9].index = c.game_index9;
        game.players[0].group = c.game_group0;
        game.players[1].group = c.game_group1;
        game.players[2].group = c.game_group2;
        game.players[9].group = c.game_group9;
    }

    void setup(const UpdatesCase& c) {
        info[0].colour = c.setup_colour0;
        info[1].colour = c.setup_colour1;
        info[9].colour = c.setup_colour9;
        auto bytes = std::as_writable_bytes(std::span(info, 1));
        bytes.front() = static_cast<std::byte>(c.setup_first);
        bytes.back() = static_cast<std::byte>(c.setup_last);
        game.players[0].setup_checksums[0] = c.game_sum0_0;
        game.players[0].setup_checksums[1] = c.game_sum0_1;
        game.players[0].setup_checksums[9] = c.game_sum0_9;
        game.players[1].setup_checksums[0] = c.game_sum1_0;
        game.players[1].setup_checksums[1] = c.game_sum1_1;
        game.players[1].setup_checksums[9] = c.game_sum1_9;
        game.players[2].setup_checksums[0] = c.game_sum2_0;
        game.players[2].setup_checksums[1] = c.game_sum2_1;
        game.players[2].setup_checksums[9] = c.game_sum2_9;
        game.players[9].setup_checksums[0] = c.game_sum9_0;
        game.players[9].setup_checksums[1] = c.game_sum9_1;
        game.players[9].setup_checksums[9] = c.game_sum9_9;
    }
};

// clang-format off
enum NoticePlayerBuffer : int8_t { notice_player_game };

struct NoticePlayerCase {
    const char* name{};
    uint32_t id{};
    uint8_t game_local{};
    uint8_t game_blocked0{};
    uint8_t game_status0{};
    uint32_t game_id0{};
    uint8_t game_blocked9{};
    uint8_t game_status9{};
    uint32_t game_id9{};
    oa::test::Ref match{};
    /// Index into notice_player_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum NoticePlayerCalled : uint8_t { notice_player_calls_post };

inline const auto& notice_player_cases = reference_file.cases<NoticePlayerCase, 10>("notice_player");
inline const auto& notice_player_calls = reference_file.calls<NoticePlayerCalled, 1, 6>("notice_player");

// clang-format on

void check_death_notices() {
    auto f = std::make_unique<Fixture>();
    auto& game = f->game;
    for (const auto& c : notice_player_cases) {
        game.local_seat = c.game_local;
        game.players[0].status = c.game_status0;
        game.players[0].send_block = c.game_blocked0;
        game.players[0].directplay_id = c.game_id0;
        game.players[9].status = c.game_status9;
        game.players[9].send_block = c.game_blocked9;
        game.players[9].directplay_id = c.game_id9;
        const auto* seat = net_death_notice_player(game, c.id);
        OA_CHECK((seat != nullptr) == (c.call_count == 1));
        if (seat && c.call_count) {
            const auto& post = notice_player_calls[c.first_call];
            OA_CHECK(post.called == notice_player_calls_post);
            OA_CHECK(post.arguments[0].buffer == notice_player_game);
            const auto at =
                reinterpret_cast<const uint8_t*>(seat) - reinterpret_cast<const uint8_t*>(&game);
            OA_CHECK(at == post.arguments[0].offset);
        }
    }
}

void check_seats() {
    constexpr auto rules = sim::core::seats::seat_rules;
    auto f = std::make_unique<Fixture>();
    for (const auto& c : machine_cases)
        OA_CHECK((shared::first_machine_player_id<Seat, Access>(f->seats(c), rules) == c.result));
    for (const auto& c : human_cases)
        OA_CHECK((shared::first_id_with_status<Seat, Access>(f->seats(c), 1, rules) == c.result));
    for (const auto& c : index_cases)
        OA_CHECK((shared::seat_index_of<Seat, Access>(f->seats(c), c.id, rules) == c.result));
    for (const auto& c : lookup_cases) {
        const auto* found = shared::seat_of_id<Seat, Access>(f->seats(c), c.id, rules);
        OA_CHECK((found != nullptr) == (c.result.buffer == lookup_game));
        if (found) {
            const auto at = reinterpret_cast<const uint8_t*>(found) -
                            reinterpret_cast<const uint8_t*>(&f->game);
            OA_CHECK(at == c.result.offset);
        }
    }
    for (const auto& c : identity_cases)
        OA_CHECK((shared::seat_id<Seat, Access>(f->seats(c), c.slot, rules) == c.result));
    for (const auto& c : host_cases) {
        f->seats(c);
        f->hosts(c);
        OA_CHECK(net_setup_host_id(f->session) == c.result);
    }
    for (const auto& c : vacancy_cases) {
        const auto seats = f->seats(c);
        const uint32_t busy[] = {
            c.game_busy2,
            c.game_busy3,
            c.game_busy4,
            c.game_busy5,
            c.game_busy6,
            c.game_busy7,
            c.game_busy8
        };
        for (size_t i = 0; i < std::size(busy); ++i)
            seats[i + 2].occupied = busy[i];
        OA_CHECK((shared::free_seat_index<Seat, Access>(seats, rules) == c.result));
    }
}

template <class Case, class Change, class Call, size_t N>
void check_traffic(
    const Case& c,
    const Change* changes,
    const Call (&calls)[N],
    const std::span<const uint8_t> (&packets)[N],
    void (*run)(Session&)
) {
    auto f = std::make_unique<Fixture>();
    f->traffic(c);
    if constexpr (std::is_same_v<Case, UpdatesCase>)
        f->setup(c);
    auto expected = std::make_unique<KingdomsGame>(f->game);
    const auto info = std::to_array(f->info);
    for (size_t i = c.first_change; i < c.first_change + c.change_count; ++i) {
        const auto& change = changes[i];
        OA_CHECK(change.buffer == c.match.buffer);
        if (change.offset < sizeof *expected)
            reinterpret_cast<uint8_t*>(expected.get())[change.offset] = change.value;
        else
            OA_CHECK(false);
    }
    run(f->session);
    OA_CHECK(std::memcmp(expected.get(), &f->game, sizeof f->game) == 0);
    OA_CHECK(std::memcmp(info.data(), f->info, sizeof f->info) == 0);
    OA_CHECK(f->sent.size() == c.call_count);
    for (size_t i = 0; i < c.call_count && i < f->sent.size(); ++i) {
        const auto& sent = f->sent[i];
        const auto& call = calls[c.first_call + i];
        OA_CHECK(call.argument_count == 4);
        OA_CHECK(sent.from == call.arguments[0].offset);
        OA_CHECK(sent.to == call.arguments[1].offset);
        OA_CHECK(call.arguments[2].buffer == -2);
        OA_CHECK(sent.data.size() == static_cast<size_t>(call.arguments[3].offset));
        OA_CHECK(std::ranges::equal(sent.data, packets[c.first_call + i]));
    }
}

/// Records the order of the session calls while a host answers a mirrored seat.
struct ReplyLog {
    std::vector<ReplyCalled> calls;
    uint32_t sender{};
    std::vector<uint8_t> bytes;
};

void check_group_reply(const ReplyCase& c) {
    auto f = std::make_unique<Fixture>();
    f->seat(1, c.game_used1, c.game_id1, c.game_status1);
    f->seat(9, c.game_used9, c.game_id9, c.game_status9);
    f->hosts(c);
    f->game.send_enable = c.game_enable;
    f->game.match_phase = static_cast<int32_t>(c.game_phase);
    f->game.players[1].index = c.game_index1;
    f->game.players[9].index = c.game_index9;
    f->game.players[9].group = c.game_group9;
    f->network.receive_from = c.game_from;
    f->network.receive_to = c.game_to;
    auto data = std::to_array(c.packet_data);
    f->session.packet = data;
    ReplyLog log;
    auto& hooks = f->session.hooks;
    hooks.context = &log;
    hooks.receive = [](void* context,
                       std::span<uint8_t> packet,
                       KingdomsNetSession&,
                       SessionNotice&) -> size_t {
        auto& calls = static_cast<ReplyLog*>(context)->calls;
        const bool first = calls.empty();
        calls.push_back(reply_calls_receive);
        return first ? packet.size() : 0;
    };
    hooks.tick = [](void* context) -> uint32_t {
        static_cast<ReplyLog*>(context)->calls.push_back(reply_calls_tick);
        return 123;
    };
    hooks.broadcast = [](void* context,
                         uint32_t from,
                         std::span<const uint8_t> bytes,
                         Delivery mode) -> uint32_t {
        auto& sent = *static_cast<ReplyLog*>(context);
        sent.calls.push_back(reply_calls_broadcast);
        sent.sender = from;
        sent.bytes.assign(bytes.begin(), bytes.end());
        OA_CHECK(mode == Delivery::normal);
        return 1;
    };
    hooks.groups = [](void* context) {
        static_cast<ReplyLog*>(context)->calls.push_back(reply_calls_groups);
    };
    hooks.timeout = [](void* context) {
        static_cast<ReplyLog*>(context)->calls.push_back(reply_calls_timeout);
    };
    auto expected = std::make_unique<KingdomsGame>(f->game);
    for (size_t i = c.first_change; i < c.first_change + c.change_count; ++i) {
        const auto& change = reply_changes[i];
        OA_CHECK(change.buffer == reply_game);
        reinterpret_cast<uint8_t*>(expected.get())[change.offset] = change.value;
    }
    OA_CHECK(net_dispatch_records(f->session) == c.result);
    OA_CHECK(std::memcmp(&f->game, expected.get(), sizeof f->game) == 0);
    OA_CHECK(std::ranges::equal(data, c.packet_data));
    OA_CHECK(log.calls.size() == c.call_count);
    for (size_t i = 0; i < c.call_count && i < log.calls.size(); ++i) {
        const auto& call = reply_calls[c.first_call + i];
        OA_CHECK(log.calls[i] == call.called);
        if (call.called == reply_calls_broadcast) {
            constexpr uint8_t reply[] = {0x20, 0x79, 0x56, 0x34, 0x12, 7};
            OA_CHECK(log.sender == call.arguments[0].offset);
            OA_CHECK(log.bytes.size() == static_cast<size_t>(call.arguments[2].offset));
            OA_CHECK(std::ranges::equal(log.bytes, reply));
        }
    }
}

void check_colour_reply() {
    auto f = std::make_unique<Fixture>();
    const auto& c = updates_cases[std::size(updates_cases) - 1];
    f->traffic(c);
    uint8_t buffer[2]{};
    f->session.packet = buffer;
    auto& hooks = f->session.hooks;
    hooks.receive =
        [](void*, std::span<uint8_t> data, KingdomsNetSession&, SessionNotice&) -> size_t {
        if (data.front())
            return 0;
        data[0] = 23;
        data[1] = 9;
        return 2;
    };
    hooks.tick = [](void*) -> uint32_t { return 123; };
    hooks.timeout = [](void*) {};
    hooks.groups = [](void*) {};
    f->network.receive_from = c.game_id9;
    f->network.receive_to = c.game_id1;
    OA_CHECK(net_dispatch_records(f->session) == 1);
    OA_CHECK(f->info[1].colour == c.setup_colour1);
    OA_CHECK(f->sent.size() == 1);
    if (!f->sent.empty())
        OA_CHECK(std::ranges::equal(f->sent.front().data, updates_packets[c.first_call]));
}

void check_path(const PathCase& c) {
    movement::Navigator nav{};
    nav.unit = 1;
    nav.flags = c.nav_flags;
    nav.point_count = c.nav_count;
    nav.anchor_x = c.nav_points[0];
    nav.anchor_z = c.nav_points[1];
    nav.goal_cell_x = c.nav_points[2];
    nav.goal_cell_z = c.nav_points[3];
    const movement::PathWaypoint third{c.nav_points[4], c.nav_points[5]};
    std::memcpy(nav.points, &third, sizeof third);
    KingdomsUnit unit{};
    unit.motion = 1;
    unit.def = 1;
    unit.seat = 1;
    unit.footprint_x = c.unit_fx;
    unit.footprint_z = c.unit_fz;
    unit.squad_index = c.unit_slot;
    movement::Motion motion{};
    motion.rest_heading = c.motion_heading;
    motion.flags = c.motion_flags;
    KingdomsUnitDef definition{};
    definition.trait_flags = c.definition_traits;
    definition.min_water_depth = c.definition_depth;
    Seat player{};
    player.squads = 1;
    orders::SquadSlot slots[100]{};
    slots[1].occupied = static_cast<int32_t>(c.squads_occupied);
    slots[1].ground_top_speed = c.squads_land;
    slots[1].floater_top_speed = c.squads_water;
    auto game = std::make_unique<KingdomsGame>();
    game->map_pixels_x = static_cast<int32_t>(c.game_width);
    game->map_pixels_y = static_cast<int32_t>(c.game_height);
    std::array<uint8_t, 32> words{};
    words.fill(0xa5);
    oa::netgame::store_u32(words.data(), c.words_first);
    oa::netgame::BitWriter writer{};
    oa::netgame::bit_writer_attach(
        &writer, words.data(), c.cursor_capacity, c.cursor_word, c.cursor_bit
    );
    auto expected = words;
    auto after = nav;
    uint32_t cursor[] = {c.cursor_word, c.cursor_bit, c.cursor_capacity};
    for (size_t i = c.first_change; i < c.first_change + c.change_count; ++i) {
        const auto& change = path_changes[i];
        if (change.buffer == path_nav && change.offset < sizeof after)
            reinterpret_cast<uint8_t*>(&after)[change.offset] = change.value;
        else if (change.buffer == path_cursor && change.offset < sizeof cursor)
            reinterpret_cast<uint8_t*>(cursor)[change.offset] = change.value;
        else if (change.buffer == path_words && change.offset < expected.size())
            expected[change.offset] = change.value;
        else
            OA_CHECK(false);
    }
    net_pack_path_state(
        nav, unit, motion, definition, &player, slots, *game, c.game_xbits, c.game_zbits, writer
    );
    OA_CHECK(writer.error == oa::netgame::WireError::ok);
    OA_CHECK(writer.word_index == cursor[0]);
    OA_CHECK(writer.bit_position == cursor[1]);
    OA_CHECK(writer.capacity_words == cursor[2]);
    OA_CHECK(words == expected);
    OA_CHECK(std::memcmp(&nav, &after, sizeof nav) == 0);
}

// clang-format off
enum PathChangeBuffer : int8_t { path_change_path, path_change_unit, path_change_motion };

struct PathChangeCase {
    const char* name{};
    oa::test::Ref nav{};
    oa::test::Ref path_unit{};
    uint8_t path_flags{};
    oa::test::Ref unit_motion{};
    uint16_t motion_flags{};
    uint32_t result{};
};

inline const auto& path_change_cases = reference_file.cases<PathChangeCase, 32>("path_change");

// clang-format on

void check_path_changes() {
    for (const auto& c : path_change_cases) {
        movement::Navigator nav{};
        nav.flags = c.path_flags;
        movement::Motion motion{};
        motion.flags = c.motion_flags;
        OA_CHECK(net_path_changed(nav, motion) == c.result);
    }
}
} // namespace

int main() {
    check_path_changes();
    check_death_notices();
    check_seats();
    check_colour_reply();
    for (const auto& c : reply_cases)
        check_group_reply(c);
    for (const auto& c : groups_cases)
        check_traffic(c, groups_changes, groups_calls, groups_packets, net_exchange_machine_group);
    for (const auto& c : updates_cases)
        check_traffic(c, updates_changes, updates_calls, updates_packets, net_send_player_setup);
    for (const auto& c : path_cases)
        check_path(c);
    return oa::test::check_exit_status();
}
