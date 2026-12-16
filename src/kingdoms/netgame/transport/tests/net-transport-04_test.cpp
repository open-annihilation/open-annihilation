// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms sessions, delivery and player management on an in-memory network.

#include "oa/kingdoms/netgame/transport/session.hpp"

#include "oa/kingdoms/core/net.h"
#include "oa/netgame/transport/session.hpp"
#include "oa/test/check.hpp"

#include <array>
#include <cstddef>
#include <cstring>
#include <memory>
#include <span>
#include <stdint.h>
#include <string_view>
#include <vector>

namespace {

namespace net = oa::netgame;
namespace dp = net::dplay;
namespace session = net::session;
using oa::kingdoms::KingdomsNetSession;

// clang-format off
// Reference cases, generated: set zgwhsnwngn, 3 cases. Do not edit by hand.
enum NetInitMultiplayerBuffer : int8_t { net_init_multiplayer_state, net_init_multiplayer_identity, net_init_multiplayer_application, net_init_multiplayer_provider, net_init_multiplayer_methods, net_init_multiplayer_endpoint };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct NetInitMultiplayerRef {
    int8_t buffer{};
    int64_t offset{};
};
struct NetInitMultiplayerCase {
    NetInitMultiplayerRef session{};
    NetInitMultiplayerRef service{};
    NetInitMultiplayerRef game{};
    uint8_t application_guid[16]{};
    uint32_t delivery{};
    uint8_t result{};
    bool delivery_written{};
    uint32_t delivery_after{};
    /// Index into net_init_multiplayer_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into net_init_multiplayer_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr NetInitMultiplayerCase net_init_multiplayer_cases[] = {
    {{net_init_multiplayer_state, 0}, {net_init_multiplayer_identity, 0}, {net_init_multiplayer_application, 0}, {99u, 7u, 130u, 178u, 241u, 27u, 210u, 17u, 148u, 154u, 0u, 16u, 75u, 31u, 172u, 16u}, 1u, 1u, true, 0u, 0, 19, 0, 2},
    {{net_init_multiplayer_state, 0}, {net_init_multiplayer_identity, 0}, {net_init_multiplayer_application, 0}, {99u, 7u, 130u, 178u, 241u, 27u, 210u, 17u, 148u, 154u, 0u, 16u, 75u, 31u, 172u, 16u}, 1u, 0u, true, 0u, 19, 15, 2, 1},
    {{net_init_multiplayer_state, 0}, {net_init_multiplayer_identity, 0}, {net_init_multiplayer_application, 0}, {99u, 7u, 130u, 178u, 241u, 27u, 210u, 17u, 148u, 154u, 0u, 16u, 75u, 31u, 172u, 16u}, 1u, 0u, true, 0u, 34, 17, 3, 2},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct NetInitMultiplayerChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr NetInitMultiplayerChange net_init_multiplayer_changes[] = {
    {net_init_multiplayer_state, 1248, 0x63},
    {net_init_multiplayer_state, 1249, 0x07},
    {net_init_multiplayer_state, 1250, 0x82},
    {net_init_multiplayer_state, 1251, 0xb2},
    {net_init_multiplayer_state, 1252, 0xf1},
    {net_init_multiplayer_state, 1253, 0x1b},
    {net_init_multiplayer_state, 1254, 0xd2},
    {net_init_multiplayer_state, 1255, 0x11},
    {net_init_multiplayer_state, 1256, 0x94},
    {net_init_multiplayer_state, 1257, 0x9a},
    {net_init_multiplayer_state, 1259, 0x10},
    {net_init_multiplayer_state, 1260, 0x4b},
    {net_init_multiplayer_state, 1261, 0x1f},
    {net_init_multiplayer_state, 1262, 0xac},
    {net_init_multiplayer_state, 1263, 0x10},
    {net_init_multiplayer_state, 1377, 0x18},
    {net_init_multiplayer_state, 1379, 0x38},
    {net_init_multiplayer_state, 1381, 0x1a},
    {net_init_multiplayer_state, 1383, 0x38},
    {net_init_multiplayer_state, 1248, 0x63},
    {net_init_multiplayer_state, 1249, 0x07},
    {net_init_multiplayer_state, 1250, 0x82},
    {net_init_multiplayer_state, 1251, 0xb2},
    {net_init_multiplayer_state, 1252, 0xf1},
    {net_init_multiplayer_state, 1253, 0x1b},
    {net_init_multiplayer_state, 1254, 0xd2},
    {net_init_multiplayer_state, 1255, 0x11},
    {net_init_multiplayer_state, 1256, 0x94},
    {net_init_multiplayer_state, 1257, 0x9a},
    {net_init_multiplayer_state, 1259, 0x10},
    {net_init_multiplayer_state, 1260, 0x4b},
    {net_init_multiplayer_state, 1261, 0x1f},
    {net_init_multiplayer_state, 1262, 0xac},
    {net_init_multiplayer_state, 1263, 0x10},
    {net_init_multiplayer_state, 1248, 0x63},
    {net_init_multiplayer_state, 1249, 0x07},
    {net_init_multiplayer_state, 1250, 0x82},
    {net_init_multiplayer_state, 1251, 0xb2},
    {net_init_multiplayer_state, 1252, 0xf1},
    {net_init_multiplayer_state, 1253, 0x1b},
    {net_init_multiplayer_state, 1254, 0xd2},
    {net_init_multiplayer_state, 1255, 0x11},
    {net_init_multiplayer_state, 1256, 0x94},
    {net_init_multiplayer_state, 1257, 0x9a},
    {net_init_multiplayer_state, 1259, 0x10},
    {net_init_multiplayer_state, 1260, 0x4b},
    {net_init_multiplayer_state, 1261, 0x1f},
    {net_init_multiplayer_state, 1262, 0xac},
    {net_init_multiplayer_state, 1263, 0x10},
    {net_init_multiplayer_state, 1377, 0x18},
    {net_init_multiplayer_state, 1379, 0x38},
};
enum NetInitMultiplayerCalled : uint8_t { net_init_multiplayer_calls_open, net_init_multiplayer_calls_query };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct NetInitMultiplayerCall {
    NetInitMultiplayerCalled called{};
    uint8_t argument_count{};
    NetInitMultiplayerRef arguments[3]{};
    NetInitMultiplayerRef result{};
};
inline constexpr NetInitMultiplayerCall net_init_multiplayer_calls[] = {
    {net_init_multiplayer_calls_open, 3, {{net_init_multiplayer_state, 1264}, {net_init_multiplayer_state, 1376}, {-1, 0}}, {-1, 0}},
    {net_init_multiplayer_calls_query, 3, {{net_init_multiplayer_provider, 0}, {-3, 0}, {net_init_multiplayer_state, 1380}}, {-1, 0}},
    {net_init_multiplayer_calls_open, 3, {{net_init_multiplayer_state, 1264}, {net_init_multiplayer_state, 1376}, {-1, 0}}, {-1, 2147500037}},
    {net_init_multiplayer_calls_open, 3, {{net_init_multiplayer_state, 1264}, {net_init_multiplayer_state, 1376}, {-1, 0}}, {-1, 0}},
    {net_init_multiplayer_calls_query, 3, {{net_init_multiplayer_provider, 0}, {-3, 0}, {net_init_multiplayer_state, 1380}}, {-1, 2147500037}},
};
// End of reference cases zgwhsnwngn.

// Reference cases, generated: set knvtkkhzzq, 4 cases. Do not edit by hand.
enum NetJoinSessionBuffer : int8_t { net_join_session_state, net_join_session_provider, net_join_session_methods, net_join_session_reply };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct NetJoinSessionRef {
    int8_t buffer{};
    int64_t offset{};
};
struct NetJoinSessionCase {
    NetJoinSessionRef session{};
    uint32_t part_a{};
    uint32_t part_b{};
    uint32_t part_c{};
    uint32_t part_d{};
    NetJoinSessionRef state_active{};
    uint8_t state_application[16]{};
    uint32_t state_limit{};
    uint32_t state_flags{};
    uint8_t reply_instance[16]{};
    uint32_t result{};
    /// Index into net_join_session_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into net_join_session_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr NetJoinSessionCase net_join_session_cases[] = {
    {{net_join_session_state, 0}, 1985229328u, 4275878552u, 541089920u, 19088743u, {-1, 0}, {99u, 7u, 130u, 178u, 241u, 27u, 210u, 17u, 148u, 154u, 0u, 16u, 75u, 31u, 172u, 16u}, 8u, 65535u, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0, 0, 0, 0},
    {{net_join_session_state, 0}, 1985229328u, 4275878552u, 541089920u, 19088743u, {net_join_session_provider, 0}, {99u, 7u, 130u, 178u, 241u, 27u, 210u, 17u, 148u, 154u, 0u, 16u, 75u, 31u, 172u, 16u}, 8u, 65535u, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0, 35, 0, 1},
    {{net_join_session_state, 0}, 1985229328u, 4275878552u, 541089920u, 19088743u, {net_join_session_provider, 0}, {99u, 7u, 130u, 178u, 241u, 27u, 210u, 17u, 148u, 154u, 0u, 16u, 75u, 31u, 172u, 16u}, 8u, 65535u, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 1u, 35, 35, 1, 2},
    {{net_join_session_state, 0}, 1985229328u, 4275878552u, 541089920u, 19088743u, {net_join_session_provider, 0}, {99u, 7u, 130u, 178u, 241u, 27u, 210u, 17u, 148u, 154u, 0u, 16u, 75u, 31u, 172u, 16u}, 8u, 65535u, {34u, 51u, 68u, 85u, 102u, 119u, 136u, 153u, 170u, 187u, 204u, 221u, 238u, 255u, 17u, 34u}, 1u, 70, 35, 3, 5},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct NetJoinSessionChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr NetJoinSessionChange net_join_session_changes[] = {
    {net_join_session_state, 1280, 0x50},
    {net_join_session_state, 1284, 0x04},
    {net_join_session_state, 1285, 0x80},
    {net_join_session_state, 1288, 0x10},
    {net_join_session_state, 1289, 0x32},
    {net_join_session_state, 1290, 0x54},
    {net_join_session_state, 1291, 0x76},
    {net_join_session_state, 1292, 0x98},
    {net_join_session_state, 1293, 0xba},
    {net_join_session_state, 1294, 0xdc},
    {net_join_session_state, 1295, 0xfe},
    {net_join_session_state, 1296, 0x80},
    {net_join_session_state, 1297, 0x60},
    {net_join_session_state, 1298, 0x40},
    {net_join_session_state, 1299, 0x20},
    {net_join_session_state, 1300, 0x67},
    {net_join_session_state, 1301, 0x45},
    {net_join_session_state, 1302, 0x23},
    {net_join_session_state, 1303, 0x01},
    {net_join_session_state, 1304, 0x63},
    {net_join_session_state, 1305, 0x07},
    {net_join_session_state, 1306, 0x82},
    {net_join_session_state, 1307, 0xb2},
    {net_join_session_state, 1308, 0xf1},
    {net_join_session_state, 1309, 0x1b},
    {net_join_session_state, 1310, 0xd2},
    {net_join_session_state, 1311, 0x11},
    {net_join_session_state, 1312, 0x94},
    {net_join_session_state, 1313, 0x9a},
    {net_join_session_state, 1315, 0x10},
    {net_join_session_state, 1316, 0x4b},
    {net_join_session_state, 1317, 0x1f},
    {net_join_session_state, 1318, 0xac},
    {net_join_session_state, 1319, 0x10},
    {net_join_session_state, 1320, 0x00},
    {net_join_session_state, 1280, 0x50},
    {net_join_session_state, 1284, 0x04},
    {net_join_session_state, 1285, 0x80},
    {net_join_session_state, 1288, 0x10},
    {net_join_session_state, 1289, 0x32},
    {net_join_session_state, 1290, 0x54},
    {net_join_session_state, 1291, 0x76},
    {net_join_session_state, 1292, 0x98},
    {net_join_session_state, 1293, 0xba},
    {net_join_session_state, 1294, 0xdc},
    {net_join_session_state, 1295, 0xfe},
    {net_join_session_state, 1296, 0x80},
    {net_join_session_state, 1297, 0x60},
    {net_join_session_state, 1298, 0x40},
    {net_join_session_state, 1299, 0x20},
    {net_join_session_state, 1300, 0x67},
    {net_join_session_state, 1301, 0x45},
    {net_join_session_state, 1302, 0x23},
    {net_join_session_state, 1303, 0x01},
    {net_join_session_state, 1304, 0x63},
    {net_join_session_state, 1305, 0x07},
    {net_join_session_state, 1306, 0x82},
    {net_join_session_state, 1307, 0xb2},
    {net_join_session_state, 1308, 0xf1},
    {net_join_session_state, 1309, 0x1b},
    {net_join_session_state, 1310, 0xd2},
    {net_join_session_state, 1311, 0x11},
    {net_join_session_state, 1312, 0x94},
    {net_join_session_state, 1313, 0x9a},
    {net_join_session_state, 1315, 0x10},
    {net_join_session_state, 1316, 0x4b},
    {net_join_session_state, 1317, 0x1f},
    {net_join_session_state, 1318, 0xac},
    {net_join_session_state, 1319, 0x10},
    {net_join_session_state, 1320, 0x00},
    {net_join_session_state, 1280, 0x50},
    {net_join_session_state, 1284, 0x04},
    {net_join_session_state, 1285, 0x80},
    {net_join_session_state, 1288, 0x22},
    {net_join_session_state, 1289, 0x33},
    {net_join_session_state, 1290, 0x44},
    {net_join_session_state, 1291, 0x55},
    {net_join_session_state, 1292, 0x66},
    {net_join_session_state, 1293, 0x77},
    {net_join_session_state, 1294, 0x88},
    {net_join_session_state, 1295, 0x99},
    {net_join_session_state, 1296, 0xaa},
    {net_join_session_state, 1297, 0xbb},
    {net_join_session_state, 1298, 0xcc},
    {net_join_session_state, 1299, 0xdd},
    {net_join_session_state, 1300, 0xee},
    {net_join_session_state, 1301, 0xff},
    {net_join_session_state, 1302, 0x11},
    {net_join_session_state, 1303, 0x22},
    {net_join_session_state, 1304, 0x63},
    {net_join_session_state, 1305, 0x07},
    {net_join_session_state, 1306, 0x82},
    {net_join_session_state, 1307, 0xb2},
    {net_join_session_state, 1308, 0xf1},
    {net_join_session_state, 1309, 0x1b},
    {net_join_session_state, 1310, 0xd2},
    {net_join_session_state, 1311, 0x11},
    {net_join_session_state, 1312, 0x94},
    {net_join_session_state, 1313, 0x9a},
    {net_join_session_state, 1315, 0x10},
    {net_join_session_state, 1316, 0x4b},
    {net_join_session_state, 1317, 0x1f},
    {net_join_session_state, 1318, 0xac},
    {net_join_session_state, 1319, 0x10},
    {net_join_session_state, 1320, 0x00},
};
enum NetJoinSessionCalled : uint8_t { net_join_session_calls_request, net_join_session_calls_lookup, net_join_session_calls_allocate, net_join_session_calls_release };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct NetJoinSessionCall {
    NetJoinSessionCalled called{};
    uint8_t argument_count{};
    NetJoinSessionRef arguments[3]{};
    NetJoinSessionRef result{};
};
inline constexpr NetJoinSessionCall net_join_session_calls[] = {
    {net_join_session_calls_request, 3, {{net_join_session_provider, 0}, {net_join_session_state, 1280}, {-1, 1}}, {-1, 2289500380}},
    {net_join_session_calls_request, 3, {{net_join_session_provider, 0}, {net_join_session_state, 1280}, {-1, 1}}, {-1, 0}},
    {net_join_session_calls_lookup, 3, {{net_join_session_provider, 0}, {-1, 0}, {-2, 0}}, {-1, 2147500037}},
    {net_join_session_calls_request, 3, {{net_join_session_provider, 0}, {net_join_session_state, 1280}, {-1, 1}}, {-1, 0}},
    {net_join_session_calls_lookup, 3, {{net_join_session_provider, 0}, {-1, 0}, {-2, 0}}, {-1, 2289500190}},
    {net_join_session_calls_allocate, 2, {{-3, 0}, {-1, 80}}, {net_join_session_reply, 0}},
    {net_join_session_calls_lookup, 3, {{net_join_session_provider, 0}, {net_join_session_reply, 0}, {-2, 0}}, {-1, 0}},
    {net_join_session_calls_release, 1, {{net_join_session_reply, 0}}, {-1, 0}},
};
// End of reference cases knvtkkhzzq.

// Reference cases, generated: set wjhpqxxxmk, 6 cases. Do not edit by hand.
enum NetPasswordRequiredBuffer : int8_t { net_password_required_state, net_password_required_connection, net_password_required_description };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct NetPasswordRequiredRef {
    int8_t buffer{};
    int64_t offset{};
};
struct NetPasswordRequiredCase {
    NetPasswordRequiredRef session{};
    uint32_t state_flags{};
    NetPasswordRequiredRef state_lobby{};
    uint32_t description_flags{};
    uint32_t result{};
};
inline constexpr NetPasswordRequiredCase net_password_required_cases[] = {
    {{net_password_required_state, 0}, 32772u, {-1, 0}, 1024u, 0u},
    {{net_password_required_state, 0}, 33796u, {-1, 0}, 0u, 1024u},
    {{net_password_required_state, 0}, 4294966271u, {-1, 0}, 1024u, 0u},
    {{net_password_required_state, 0}, 1024u, {net_password_required_connection, 0}, 32772u, 0u},
    {{net_password_required_state, 0}, 0u, {net_password_required_connection, 0}, 1024u, 1024u},
    {{net_password_required_state, 0}, 0u, {net_password_required_connection, 0}, 4294967295u, 1024u},
};
// End of reference cases wjhpqxxxmk.

// Reference cases, generated: set svsjgpsmzj, 2 cases. Do not edit by hand.
enum NetLeaveSessionBuffer : int8_t { net_leave_session_state, net_leave_session_provider, net_leave_session_methods };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct NetLeaveSessionRef {
    int8_t buffer{};
    int64_t offset{};
};
struct NetLeaveSessionCase {
    NetLeaveSessionRef session{};
    NetLeaveSessionRef state_active{};
    uint32_t result{};
    /// Index into net_leave_session_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr NetLeaveSessionCase net_leave_session_cases[] = {
    {{net_leave_session_state, 0}, {-1, 0}, 1u, 0, 0},
    {{net_leave_session_state, 0}, {net_leave_session_provider, 0}, 1u, 0, 1},
};
enum NetLeaveSessionCalled : uint8_t { net_leave_session_calls_request };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct NetLeaveSessionCall {
    NetLeaveSessionCalled called{};
    uint8_t argument_count{};
    NetLeaveSessionRef arguments[1]{};
    NetLeaveSessionRef result{};
};
inline constexpr NetLeaveSessionCall net_leave_session_calls[] = {
    {net_leave_session_calls_request, 1, {{net_leave_session_provider, 0}}, {-1, 0}},
};
// End of reference cases svsjgpsmzj.
// clang-format on

/// Replays a case's byte changes on the initial contents of one output buffer.
template <class Case, class Change, size_t N>
void apply_changes(
    const Case& c,
    const Change (&changes)[N],
    int8_t buffer,
    std::span<uint8_t> bytes,
    size_t start = 0
) {
    for (const auto& change : std::span(changes).subspan(c.first_change, c.change_count)) {
        if (change.buffer != buffer)
            continue;
        const size_t index = change.offset - start;
        OA_CHECK(index < bytes.size());
        if (index < bytes.size())
            bytes[index] = change.value;
    }
}

/// Sets up an idle engine and the session used for the Kingdoms game list.
struct Room {
    std::unique_ptr<dp::Engine> engine{std::make_unique<dp::Engine>()};
    session::Session state{};

    /// Binds the engine only for a session with an active connection.
    explicit Room(bool connected, const dp::EngineIo& io = {}) {
        dp::engine_init(engine.get(), {}, io);
        net::WireRules rules{};
        OA_CHECK(
            net::parse_application_guid(
                "{B2820763-1BF1-11D2-949A-00104B1FAC10}", rules.application_guid.data()
            )
        );
        rules.session_flags = OA_KINGDOMS_NET_DESC_FLAGS;
        rules.join_version_word = 0x11;
        rules.join_version_mark = 0;
        session::session_init_multiplay(&state, {connected ? engine.get() : nullptr}, {});
        session::session_use_rules(&state, rules);
    }

    /// Seats one local player and one guest for calls that take player ids.
    void seat_players() {
        engine->state = dp::EngineState::open_host;
        auto& local = engine->players[0];
        local.used = local.local = true;
        local.info.id = 41;
        auto& guest = engine->players[1];
        guest.used = true;
        guest.info.id = 42;
        guest.info.system_id = 40;
        auto& remote = engine->players[2];
        remote.used = true;
        remote.info.id = 40;
        remote.info.flags = dp::player_flag::system_player;
    }
};

/// Checks binding, the application identity and the initial delivery setting.
void check_initialization() {
    for (const auto& c : net_init_multiplayer_cases) {
        auto engine = std::make_unique<dp::Engine>();
        dp::engine_init(engine.get(), {}, {});
        const auto calls =
            std::span(net_init_multiplayer_calls).subspan(c.first_call, c.call_count);
        const bool bound = calls.back().called == net_init_multiplayer_calls_query &&
                           calls.back().result.offset == 0;
        std::array<uint8_t, sizeof(KingdomsNetSession)> expected{};
        apply_changes(c, net_init_multiplayer_changes, net_init_multiplayer_state, expected);
        session::Session state{};
        state.guaranteed = c.delivery != 0;
        dp::Guid app{};
        std::memcpy(app.bytes, c.application_guid, 16);
        session::session_init_multiplay(&state, {bound ? engine.get() : nullptr}, app);
        OA_CHECK(static_cast<uint8_t>(state.initialized) == c.result);
        OA_CHECK(static_cast<uint32_t>(state.guaranteed) == c.delivery_after);
        OA_CHECK(
            std::memcmp(
                state.application.bytes,
                expected.data() + offsetof(KingdomsNetSession, application_guid),
                16
            ) == 0
        );
        OA_CHECK(state.backend.engine == (bound ? engine.get() : nullptr));
    }
}

/// Checks the description even when the requested game is no longer listed.
void check_join() {
    for (const auto& c : net_join_session_cases) {
        Room room(c.state_active.buffer == net_join_session_provider);
        auto& state = room.state;
        auto& engine = *room.engine;
        dp::Guid instance{};
        net::store_u32(instance.bytes, c.part_a);
        net::store_u32(instance.bytes + 4, c.part_b);
        net::store_u32(instance.bytes + 8, c.part_c);
        net::store_u32(instance.bytes + 12, c.part_d);
        OA_CHECK(std::memcmp(state.application.bytes, c.state_application, 16) == 0);
        state.desc.flags = c.state_flags;
        state.desc.max_players = c.state_limit;
        // A listed game answers the join on the first service pass.
        if (c.call_count >= 2) {
            engine.session_count = 1;
            engine.sessions[0].instance = instance;
            const auto& response = net_join_session_calls[c.first_call + c.call_count - 1];
            const bool refreshed = response.called == net_join_session_calls_release;
            std::memcpy(
                engine.sessions[0].desc.instance_guid,
                refreshed ? c.reply_instance : instance.bytes,
                16
            );
            engine.io.send_stream = [](void*, const dp::Address&, const uint8_t*, size_t) {
                return true;
            };
            state.backend.context = &engine;
            state.backend.pump = [](void* context, uint32_t) {
                auto& peer = *static_cast<dp::Engine*>(context);
                peer.state = dp::EngineState::open_client;
                peer.request_pending = false;
            };
        }
        OA_CHECK(static_cast<uint32_t>(session::session_join_game(&state, instance)) == c.result);
        if (c.call_count) {
            const auto& open = net_join_session_calls[c.first_call];
            OA_CHECK(session::session_last_join_result(&state) == open.result.offset);
            OA_CHECK(open.arguments[1].offset == offsetof(KingdomsNetSession, desc_size));
        }
        std::array<uint8_t, 80> expected{}, actual{};
        constexpr size_t start = offsetof(KingdomsNetSession, desc_size);
        net::store_u32(
            expected.data() + (offsetof(KingdomsNetSession, desc_flags) - start), c.state_flags
        );
        net::store_u32(
            expected.data() + (offsetof(KingdomsNetSession, desc_max_players) - start),
            c.state_limit
        );
        apply_changes(c, net_join_session_changes, net_join_session_state, expected, start);
        if (!c.call_count) {
            OA_CHECK(state.desc.flags == c.state_flags);
            OA_CHECK(state.desc.max_players == c.state_limit);
            OA_CHECK(std::memcmp(state.desc.application_guid, c.state_application, 16) == 0);
        } else {
            OA_CHECK(
                net::encode_session_desc(state.desc, actual.data(), actual.size()) ==
                net::WireError::ok
            );
            OA_CHECK(actual == expected);
        }
    }
}

/// Checks both sources for the password flag with conflicting descriptions.
void check_password() {
    for (const auto& c : net_password_required_cases) {
        Room room(c.state_lobby.buffer == net_password_required_connection);
        room.state.desc.flags = c.state_flags;
        room.engine->desc.flags = c.description_flags;
        OA_CHECK(session::session_password_required(&room.state) == (c.result != 0));
    }
}

/// Checks closing a running game and leaving an already closed one.
void check_leave() {
    for (const auto& c : net_leave_session_cases) {
        Room room(c.state_active.buffer == net_leave_session_provider);
        if (room.state.initialized)
            room.seat_players();
        uint32_t pumps{};
        room.state.backend.context = &pumps;
        room.state.backend.pump = [](void* context, uint32_t wait) {
            OA_CHECK(wait == 0);
            ++*static_cast<uint32_t*>(context);
        };
        OA_CHECK(static_cast<uint32_t>(session::session_quit_game(&room.state)) == c.result);
        OA_CHECK(pumps == c.call_count);
        OA_CHECK(room.engine->state == dp::EngineState::idle);
        OA_CHECK(dp::engine_find_player(room.engine.get(), 41) == nullptr);
        if (c.call_count)
            OA_CHECK(net_leave_session_calls[c.first_call].result.offset == 0);
    }
}

// clang-format off
// Reference cases, generated: set rkzmwrmnpx, 4 cases. Do not edit by hand.
struct NetSetGuaranteedPacketsCase {
    uint32_t setting{};
    uint32_t delivery{};
    uint32_t result{};
    bool delivery_written{};
    uint32_t delivery_after{};
};
inline constexpr NetSetGuaranteedPacketsCase net_set_guaranteed_packets_cases[] = {
    {1u, 0u, 0u, true, 1u},
    {0u, 1u, 1u, true, 0u},
    {1u, 1u, 1u, false, 0},
    {0u, 0u, 0u, false, 0},
};
// End of reference cases rkzmwrmnpx.

// Reference cases, generated: set pjpwwgxkmw, 2 cases. Do not edit by hand.
struct NetGuaranteedPacketsCase {
    uint32_t delivery{};
    uint32_t result{};
};
inline constexpr NetGuaranteedPacketsCase net_guaranteed_packets_cases[] = {
    {0u, 0u},
    {1u, 1u},
};
// End of reference cases pjpwwgxkmw.

// Reference cases, generated: set pstngmtjpn, 5 cases. Do not edit by hand.
enum NetSendPacketBuffer : int8_t { net_send_packet_state, net_send_packet_provider, net_send_packet_methods, net_send_packet_packet };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct NetSendPacketRef {
    int8_t buffer{};
    int64_t offset{};
};
struct NetSendPacketCase {
    NetSendPacketRef session{};
    uint32_t sender{};
    uint32_t target{};
    NetSendPacketRef payload{};
    uint32_t size{};
    NetSendPacketRef state_active{};
    uint8_t packet_content[4]{};
    uint32_t delivery{};
    uint32_t result{};
    /// Index into net_send_packet_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr NetSendPacketCase net_send_packet_cases[] = {
    {{net_send_packet_state, 0}, 41u, 42u, {net_send_packet_packet, 0}, 4u, {-1, 0}, {18u, 52u, 86u, 120u}, 0u, 2289500330u, 0, 0},
    {{net_send_packet_state, 0}, 41u, 42u, {net_send_packet_packet, 0}, 4u, {net_send_packet_provider, 0}, {18u, 52u, 86u, 120u}, 0u, 0u, 0, 1},
    {{net_send_packet_state, 0}, 41u, 42u, {net_send_packet_packet, 0}, 4u, {net_send_packet_provider, 0}, {18u, 52u, 86u, 120u}, 1u, 0u, 1, 1},
    {{net_send_packet_state, 0}, 41u, 43u, {net_send_packet_packet, 0}, 4u, {net_send_packet_provider, 0}, {18u, 52u, 86u, 120u}, 1u, 2289500310u, 2, 1},
    {{net_send_packet_state, 0}, 41u, 42u, {net_send_packet_packet, 0}, 4u, {net_send_packet_provider, 0}, {18u, 52u, 86u, 120u}, 256u, 0u, 3, 1},
};
enum NetSendPacketCalled : uint8_t { net_send_packet_calls_request };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct NetSendPacketCall {
    NetSendPacketCalled called{};
    uint8_t argument_count{};
    NetSendPacketRef arguments[6]{};
    NetSendPacketRef result{};
};
inline constexpr NetSendPacketCall net_send_packet_calls[] = {
    {net_send_packet_calls_request, 6, {{net_send_packet_provider, 0}, {-1, 41}, {-1, 42}, {-1, 0}, {net_send_packet_packet, 0}, {-1, 4}}, {-1, 0}},
    {net_send_packet_calls_request, 6, {{net_send_packet_provider, 0}, {-1, 41}, {-1, 42}, {-1, 1}, {net_send_packet_packet, 0}, {-1, 4}}, {-1, 0}},
    {net_send_packet_calls_request, 6, {{net_send_packet_provider, 0}, {-1, 41}, {-1, 43}, {-1, 1}, {net_send_packet_packet, 0}, {-1, 4}}, {-1, 2289500310}},
    {net_send_packet_calls_request, 6, {{net_send_packet_provider, 0}, {-1, 41}, {-1, 42}, {-1, 1}, {net_send_packet_packet, 0}, {-1, 4}}, {-1, 0}},
};
// End of reference cases pstngmtjpn.

// Reference cases, generated: set ymhqzmhjgz, 5 cases. Do not edit by hand.
enum NetSendPacketGuaranteedBuffer : int8_t { net_send_packet_guaranteed_state, net_send_packet_guaranteed_provider, net_send_packet_guaranteed_methods, net_send_packet_guaranteed_packet };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct NetSendPacketGuaranteedRef {
    int8_t buffer{};
    int64_t offset{};
};
struct NetSendPacketGuaranteedCase {
    NetSendPacketGuaranteedRef session{};
    uint32_t sender{};
    uint32_t target{};
    NetSendPacketGuaranteedRef payload{};
    uint32_t size{};
    NetSendPacketGuaranteedRef state_active{};
    uint8_t packet_content[4]{};
    uint32_t delivery{};
    uint32_t result{};
    /// Index into net_send_packet_guaranteed_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr NetSendPacketGuaranteedCase net_send_packet_guaranteed_cases[] = {
    {{net_send_packet_guaranteed_state, 0}, 41u, 42u, {net_send_packet_guaranteed_packet, 0}, 4u, {-1, 0}, {18u, 52u, 86u, 120u}, 0u, 2289500330u, 0, 0},
    {{net_send_packet_guaranteed_state, 0}, 41u, 42u, {net_send_packet_guaranteed_packet, 0}, 4u, {net_send_packet_guaranteed_provider, 0}, {18u, 52u, 86u, 120u}, 0u, 0u, 0, 1},
    {{net_send_packet_guaranteed_state, 0}, 41u, 42u, {net_send_packet_guaranteed_packet, 0}, 4u, {net_send_packet_guaranteed_provider, 0}, {18u, 52u, 86u, 120u}, 1u, 0u, 1, 1},
    {{net_send_packet_guaranteed_state, 0}, 41u, 43u, {net_send_packet_guaranteed_packet, 0}, 4u, {net_send_packet_guaranteed_provider, 0}, {18u, 52u, 86u, 120u}, 1u, 2289500310u, 2, 1},
    {{net_send_packet_guaranteed_state, 0}, 41u, 42u, {net_send_packet_guaranteed_packet, 0}, 4u, {net_send_packet_guaranteed_provider, 0}, {18u, 52u, 86u, 120u}, 256u, 0u, 3, 1},
};
enum NetSendPacketGuaranteedCalled : uint8_t { net_send_packet_guaranteed_calls_request };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct NetSendPacketGuaranteedCall {
    NetSendPacketGuaranteedCalled called{};
    uint8_t argument_count{};
    NetSendPacketGuaranteedRef arguments[6]{};
    NetSendPacketGuaranteedRef result{};
};
inline constexpr NetSendPacketGuaranteedCall net_send_packet_guaranteed_calls[] = {
    {net_send_packet_guaranteed_calls_request, 6, {{net_send_packet_guaranteed_provider, 0}, {-1, 41}, {-1, 42}, {-1, 1}, {net_send_packet_guaranteed_packet, 0}, {-1, 4}}, {-1, 0}},
    {net_send_packet_guaranteed_calls_request, 6, {{net_send_packet_guaranteed_provider, 0}, {-1, 41}, {-1, 42}, {-1, 1}, {net_send_packet_guaranteed_packet, 0}, {-1, 4}}, {-1, 0}},
    {net_send_packet_guaranteed_calls_request, 6, {{net_send_packet_guaranteed_provider, 0}, {-1, 41}, {-1, 43}, {-1, 1}, {net_send_packet_guaranteed_packet, 0}, {-1, 4}}, {-1, 2289500310}},
    {net_send_packet_guaranteed_calls_request, 6, {{net_send_packet_guaranteed_provider, 0}, {-1, 41}, {-1, 42}, {-1, 1}, {net_send_packet_guaranteed_packet, 0}, {-1, 4}}, {-1, 0}},
};
// End of reference cases ymhqzmhjgz.

// Reference cases, generated: set qqrpgsyjtq, 4 cases. Do not edit by hand.
enum NetReceivePacketBuffer : int8_t { net_receive_packet_state, net_receive_packet_provider, net_receive_packet_methods, net_receive_packet_packet, net_receive_packet_capacity };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct NetReceivePacketRef {
    int8_t buffer{};
    int64_t offset{};
};
struct NetReceivePacketCase {
    const char* name{};
    NetReceivePacketRef session{};
    NetReceivePacketRef dest{};
    NetReceivePacketRef length{};
    NetReceivePacketRef state_active{};
    uint32_t state_sender{};
    uint32_t state_target{};
    uint32_t capacity_size{};
    uint32_t result{};
    /// Index into net_receive_packet_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into net_receive_packet_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr NetReceivePacketCase net_receive_packet_cases[] = {
    {"disconnected", {net_receive_packet_state, 0}, {net_receive_packet_packet, 0}, {net_receive_packet_capacity, 0}, {-1, 0}, 7u, 9u, 8u, 2289500330u, 0, 0, 0, 0},
    {"empty", {net_receive_packet_state, 0}, {net_receive_packet_packet, 0}, {net_receive_packet_capacity, 0}, {net_receive_packet_provider, 0}, 7u, 9u, 8u, 2289500350u, 0, 0, 0, 1},
    {"short buffer", {net_receive_packet_state, 0}, {net_receive_packet_packet, 0}, {net_receive_packet_capacity, 0}, {net_receive_packet_provider, 0}, 7u, 9u, 3u, 2289500190u, 0, 1, 1, 1},
    {"one packet", {net_receive_packet_state, 0}, {net_receive_packet_packet, 0}, {net_receive_packet_capacity, 0}, {net_receive_packet_provider, 0}, 7u, 9u, 8u, 0u, 1, 7, 2, 1},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct NetReceivePacketChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr NetReceivePacketChange net_receive_packet_changes[] = {
    {net_receive_packet_capacity, 0, 0x04},
    {net_receive_packet_state, 1364, 0x29},
    {net_receive_packet_state, 1368, 0x2a},
    {net_receive_packet_packet, 0, 0x12},
    {net_receive_packet_packet, 1, 0x34},
    {net_receive_packet_packet, 2, 0x56},
    {net_receive_packet_packet, 3, 0x78},
    {net_receive_packet_capacity, 0, 0x04},
};
enum NetReceivePacketCalled : uint8_t { net_receive_packet_calls_request };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct NetReceivePacketCall {
    NetReceivePacketCalled called{};
    uint8_t argument_count{};
    NetReceivePacketRef arguments[6]{};
    NetReceivePacketRef result{};
};
inline constexpr NetReceivePacketCall net_receive_packet_calls[] = {
    {net_receive_packet_calls_request, 6, {{net_receive_packet_provider, 0}, {net_receive_packet_state, 1364}, {net_receive_packet_state, 1368}, {-1, 1}, {net_receive_packet_packet, 0}, {net_receive_packet_capacity, 0}}, {-1, 2289500350}},
    {net_receive_packet_calls_request, 6, {{net_receive_packet_provider, 0}, {net_receive_packet_state, 1364}, {net_receive_packet_state, 1368}, {-1, 1}, {net_receive_packet_packet, 0}, {net_receive_packet_capacity, 0}}, {-1, 2289500190}},
    {net_receive_packet_calls_request, 6, {{net_receive_packet_provider, 0}, {net_receive_packet_state, 1364}, {net_receive_packet_state, 1368}, {-1, 1}, {net_receive_packet_packet, 0}, {net_receive_packet_capacity, 0}}, {-1, 0}},
};
// End of reference cases qqrpgsyjtq.
// clang-format on

/// Checks both transitions and setting the same delivery mode twice.
void check_delivery_mode() {
    for (const auto& c : net_set_guaranteed_packets_cases) {
        session::Session state{};
        state.guaranteed = c.delivery != 0;
        const auto previous = session::session_set_guaranteed(&state, c.setting != 0);
        OA_CHECK(static_cast<uint32_t>(previous) == c.result);
        const auto expected = c.delivery_written ? c.delivery_after : c.delivery;
        OA_CHECK(static_cast<uint32_t>(state.guaranteed) == expected);
    }
    for (const auto& c : net_guaranteed_packets_cases) {
        session::Session state{};
        session::session_set_guaranteed(&state, c.delivery != 0);
        OA_CHECK(static_cast<uint32_t>(state.guaranteed) == c.result);
    }
}

/// Captures the complete message before the engine reuses its storage.
struct Transmission {
    uint32_t count{};
    bool stream{};
    std::vector<uint8_t> bytes{};

    /// Accepts a datagram or an ordered stream message.
    template <bool reliable>
    static bool send(void* context, const dp::Address&, const uint8_t* data, size_t size) {
        auto& sent = *static_cast<Transmission*>(context);
        ++sent.count;
        sent.stream = reliable;
        sent.bytes.assign(data, data + size);
        return true;
    }
};

/// Checks the path, both player ids, and all payload bytes on the wire.
template <class Case, class Call, size_t N>
void check_send(const Case& c, const Call (&calls)[N], bool force) {
    Transmission sent{};
    Room room(
        c.state_active.buffer >= 0, {&sent, Transmission::send<true>, Transmission::send<false>}
    );
    room.seat_players();
    session::session_set_guaranteed(&room.state, c.delivery != 0);
    const auto wire = session::session_transport(&room.state);
    const uint32_t status =
        force ? wire.send(
                    wire.context,
                    c.sender,
                    c.target,
                    net::send_flag_guaranteed,
                    c.packet_content,
                    c.size
                )
              : session::session_send(&room.state, c.sender, c.target, c.packet_content, c.size);
    OA_CHECK(status == c.result);
    OA_CHECK(room.state.guaranteed == (c.delivery != 0));
    if (c.call_count)
        OA_CHECK(status == calls[c.first_call].result.offset);
    if (c.result) {
        OA_CHECK(sent.count == 0);
        return;
    }
    OA_CHECK(sent.count == 1);
    const auto& args = calls[c.first_call].arguments;
    OA_CHECK(static_cast<int64_t>(sent.stream) == args[3].offset);
    dp::DataMessage message{};
    if (sent.stream) {
        OA_CHECK(
            dp::decode_stream_data(sent.bytes.data(), sent.bytes.size(), &message) ==
            dp::ParseError::ok
        );
    } else {
        OA_CHECK(sent.bytes.size() >= 8);
        if (sent.bytes.size() < 8)
            return;
        message = {
            net::load_u32(sent.bytes.data()),
            net::load_u32(sent.bytes.data() + 4),
            sent.bytes.data() + 8,
            sent.bytes.size() - 8
        };
    }
    OA_CHECK(message.from_id == args[1].offset);
    OA_CHECK(message.to_id == args[2].offset);
    OA_CHECK(message.payload_size == static_cast<size_t>(args[5].offset));
    OA_CHECK(message.payload_size == sizeof c.packet_content);
    if (message.payload_size == sizeof c.packet_content)
        OA_CHECK(std::memcmp(message.payload, c.packet_content, message.payload_size) == 0);
}

/// Checks that a short read leaves the packet queued for another receive.
void check_receive() {
    for (const auto& c : net_receive_packet_cases) {
        Room room(c.state_active.buffer == net_receive_packet_provider);
        room.seat_players();
        room.state.recv_from = c.state_sender;
        room.state.recv_to = c.state_target;
        auto& engine = *room.engine;
        const bool queued = c.call_count && net_receive_packet_calls[c.first_call].result.offset !=
                                                dp::result::no_messages;
        if (queued) {
            engine.players[1].local = true;
            const uint8_t data[]{18, 52, 86, 120};
            OA_CHECK(session::session_send(&room.state, 41, 42, data, sizeof data) == 0);
        }
        uint32_t size = c.capacity_size;
        std::array<uint8_t, 8> packet{}, expected{};
        packet.fill(0xa5);
        expected = packet;
        std::array<uint8_t, 4> length{};
        net::store_u32(length.data(), size);
        std::array<uint8_t, sizeof(KingdomsNetSession)> state{};
        constexpr auto sender = offsetof(KingdomsNetSession, receive_from);
        constexpr auto target = offsetof(KingdomsNetSession, receive_to);
        net::store_u32(state.data() + sender, c.state_sender);
        net::store_u32(state.data() + target, c.state_target);
        apply_changes(c, net_receive_packet_changes, net_receive_packet_state, state);
        apply_changes(c, net_receive_packet_changes, net_receive_packet_packet, expected);
        apply_changes(c, net_receive_packet_changes, net_receive_packet_capacity, length);
        OA_CHECK(session::session_receive(&room.state, packet.data(), &size) == c.result);
        OA_CHECK(size == net::load_u32(length.data()));
        OA_CHECK(packet == expected);
        OA_CHECK(room.state.recv_from == net::load_u32(state.data() + sender));
        OA_CHECK(room.state.recv_to == net::load_u32(state.data() + target));
        if (c.call_count) {
            const auto& call = net_receive_packet_calls[c.first_call];
            OA_CHECK(call.arguments[3].offset == net::receive_flag_all);
            OA_CHECK(call.arguments[1].offset == sender);
            OA_CHECK(call.arguments[2].offset == target);
            if (call.result.offset == dp::result::buffer_too_small) {
                OA_CHECK(engine.queue_count == 1);
                const auto& retry = net_receive_packet_cases[3];
                size = retry.capacity_size;
                OA_CHECK(
                    session::session_receive(&room.state, packet.data(), &size) == retry.result
                );
                apply_changes(
                    retry, net_receive_packet_changes, net_receive_packet_packet, expected
                );
                OA_CHECK(packet == expected);
            }
            OA_CHECK(engine.queue_count == 0);
        }
    }
}

// clang-format off
// Reference cases, generated: set hjnjthsrny, 4 cases. Do not edit by hand.
enum NetAddPlayerBuffer : int8_t { net_add_player_state, net_add_player_provider, net_add_player_methods, net_add_player_output, net_add_player_brief, net_add_player_full, net_add_player_tag };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct NetAddPlayerRef {
    int8_t buffer{};
    int64_t offset{};
};
struct NetAddPlayerCase {
    const char* name{};
    NetAddPlayerRef session{};
    NetAddPlayerRef id{};
    NetAddPlayerRef short_name{};
    NetAddPlayerRef long_name{};
    NetAddPlayerRef password{};
    uint16_t word{};
    uint16_t mark{};
    NetAddPlayerRef state_active{};
    uint8_t brief_text[20]{};
    uint8_t full_text[20]{};
    uint8_t tag_text[20]{};
    uint8_t result{};
    /// Index into net_add_player_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into net_add_player_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr NetAddPlayerCase net_add_player_cases[] = {
    {"disconnected", {net_add_player_state, 0}, {net_add_player_output, 0}, {net_add_player_brief, 0}, {net_add_player_full, 0}, {net_add_player_tag, 0}, 17u, 0u, {-1, 0}, {78u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {78u, 97u, 109u, 101u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {97u, 98u, 99u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 0, 0, 0, 0},
    {"short names", {net_add_player_state, 0}, {net_add_player_output, 0}, {net_add_player_brief, 0}, {net_add_player_full, 0}, {net_add_player_tag, 0}, 17u, 0u, {net_add_player_provider, 0}, {82u, 111u, 111u, 107u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {68u, 97u, 114u, 107u, 32u, 82u, 111u, 111u, 107u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {115u, 119u, 97u, 110u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 1u, 0, 32, 0, 1},
    {"long names", {net_add_player_state, 0}, {net_add_player_output, 0}, {net_add_player_brief, 0}, {net_add_player_full, 0}, {net_add_player_tag, 0}, 43981u, 30292u, {net_add_player_provider, 0}, {65u, 66u, 67u, 68u, 69u, 70u, 71u, 72u, 73u, 74u, 75u, 76u, 77u, 78u, 79u, 80u, 81u, 0u, 0u, 0u}, {97u, 98u, 99u, 100u, 101u, 102u, 103u, 104u, 105u, 106u, 107u, 108u, 109u, 110u, 111u, 112u, 113u, 0u, 0u, 0u}, {57u, 56u, 55u, 54u, 53u, 52u, 51u, 50u, 49u, 48u, 57u, 56u, 55u, 54u, 53u, 52u, 51u, 0u, 0u, 0u}, 1u, 32, 32, 1, 1},
    {"full session", {net_add_player_state, 0}, {net_add_player_output, 0}, {net_add_player_brief, 0}, {net_add_player_full, 0}, {net_add_player_tag, 0}, 17u, 0u, {net_add_player_provider, 0}, {66u, 108u, 117u, 101u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {83u, 107u, 121u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u, 64, 32, 2, 1},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct NetAddPlayerChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr NetAddPlayerChange net_add_player_changes[] = {
    {net_add_player_state, 180, 0x44},
    {net_add_player_state, 181, 0x61},
    {net_add_player_state, 182, 0x72},
    {net_add_player_state, 183, 0x6b},
    {net_add_player_state, 184, 0x20},
    {net_add_player_state, 185, 0x52},
    {net_add_player_state, 186, 0x6f},
    {net_add_player_state, 187, 0x6f},
    {net_add_player_state, 188, 0x6b},
    {net_add_player_state, 189, 0x00},
    {net_add_player_state, 190, 0x00},
    {net_add_player_state, 191, 0x00},
    {net_add_player_state, 192, 0x00},
    {net_add_player_state, 193, 0x00},
    {net_add_player_state, 194, 0x00},
    {net_add_player_state, 195, 0x00},
    {net_add_player_state, 196, 0x52},
    {net_add_player_state, 197, 0x6f},
    {net_add_player_state, 198, 0x6f},
    {net_add_player_state, 199, 0x6b},
    {net_add_player_state, 200, 0x00},
    {net_add_player_state, 201, 0x00},
    {net_add_player_state, 202, 0x00},
    {net_add_player_state, 203, 0x00},
    {net_add_player_state, 204, 0x00},
    {net_add_player_state, 205, 0x00},
    {net_add_player_state, 206, 0x00},
    {net_add_player_state, 207, 0x00},
    {net_add_player_state, 208, 0x00},
    {net_add_player_state, 209, 0x00},
    {net_add_player_state, 210, 0x00},
    {net_add_player_state, 211, 0x00},
    {net_add_player_state, 180, 0x61},
    {net_add_player_state, 181, 0x62},
    {net_add_player_state, 182, 0x63},
    {net_add_player_state, 183, 0x64},
    {net_add_player_state, 184, 0x65},
    {net_add_player_state, 185, 0x66},
    {net_add_player_state, 186, 0x67},
    {net_add_player_state, 187, 0x68},
    {net_add_player_state, 188, 0x69},
    {net_add_player_state, 189, 0x6a},
    {net_add_player_state, 190, 0x6b},
    {net_add_player_state, 191, 0x6c},
    {net_add_player_state, 192, 0x6d},
    {net_add_player_state, 193, 0x6e},
    {net_add_player_state, 194, 0x6f},
    {net_add_player_state, 195, 0x70},
    {net_add_player_state, 196, 0x41},
    {net_add_player_state, 197, 0x42},
    {net_add_player_state, 198, 0x43},
    {net_add_player_state, 199, 0x44},
    {net_add_player_state, 200, 0x45},
    {net_add_player_state, 201, 0x46},
    {net_add_player_state, 202, 0x47},
    {net_add_player_state, 203, 0x48},
    {net_add_player_state, 204, 0x49},
    {net_add_player_state, 205, 0x4a},
    {net_add_player_state, 206, 0x4b},
    {net_add_player_state, 207, 0x4c},
    {net_add_player_state, 208, 0x4d},
    {net_add_player_state, 209, 0x4e},
    {net_add_player_state, 210, 0x4f},
    {net_add_player_state, 211, 0x50},
    {net_add_player_state, 180, 0x53},
    {net_add_player_state, 181, 0x6b},
    {net_add_player_state, 182, 0x79},
    {net_add_player_state, 183, 0x00},
    {net_add_player_state, 184, 0x00},
    {net_add_player_state, 185, 0x00},
    {net_add_player_state, 186, 0x00},
    {net_add_player_state, 187, 0x00},
    {net_add_player_state, 188, 0x00},
    {net_add_player_state, 189, 0x00},
    {net_add_player_state, 190, 0x00},
    {net_add_player_state, 191, 0x00},
    {net_add_player_state, 192, 0x00},
    {net_add_player_state, 193, 0x00},
    {net_add_player_state, 194, 0x00},
    {net_add_player_state, 195, 0x00},
    {net_add_player_state, 196, 0x42},
    {net_add_player_state, 197, 0x6c},
    {net_add_player_state, 198, 0x75},
    {net_add_player_state, 199, 0x65},
    {net_add_player_state, 200, 0x00},
    {net_add_player_state, 201, 0x00},
    {net_add_player_state, 202, 0x00},
    {net_add_player_state, 203, 0x00},
    {net_add_player_state, 204, 0x00},
    {net_add_player_state, 205, 0x00},
    {net_add_player_state, 206, 0x00},
    {net_add_player_state, 207, 0x00},
    {net_add_player_state, 208, 0x00},
    {net_add_player_state, 209, 0x00},
    {net_add_player_state, 210, 0x00},
    {net_add_player_state, 211, 0x00},
};
enum NetAddPlayerCalled : uint8_t { net_add_player_calls_request };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct NetAddPlayerCall {
    NetAddPlayerCalled called{};
    uint8_t argument_count{};
    NetAddPlayerRef arguments[7]{};
    NetAddPlayerRef result{};
};
inline constexpr NetAddPlayerCall net_add_player_calls[] = {
    {net_add_player_calls_request, 7, {{net_add_player_provider, 0}, {net_add_player_output, 0}, {-2, 0}, {-1, 0}, {-2, 0}, {-1, 21}, {-1, 0}}, {-1, 0}},
    {net_add_player_calls_request, 7, {{net_add_player_provider, 0}, {net_add_player_output, 0}, {-2, 0}, {-1, 0}, {-2, 0}, {-1, 21}, {-1, 0}}, {-1, 0}},
    {net_add_player_calls_request, 7, {{net_add_player_provider, 0}, {net_add_player_output, 0}, {-2, 0}, {-1, 0}, {-2, 0}, {-1, 21}, {-1, 0}}, {-1, 2289500220}},
};
// End of reference cases hjnjthsrny.

// Reference cases, generated: set kvxxvjqkjs, 3 cases. Do not edit by hand.
enum NetRemovePlayerBuffer : int8_t { net_remove_player_state, net_remove_player_provider, net_remove_player_methods };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct NetRemovePlayerRef {
    int8_t buffer{};
    int64_t offset{};
};
struct NetRemovePlayerCase {
    NetRemovePlayerRef session{};
    uint32_t player{};
    NetRemovePlayerRef state_active{};
    uint8_t result{};
    /// Index into net_remove_player_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr NetRemovePlayerCase net_remove_player_cases[] = {
    {{net_remove_player_state, 0}, 41u, {-1, 0}, 0u, 0, 0},
    {{net_remove_player_state, 0}, 41u, {net_remove_player_provider, 0}, 1u, 0, 1},
    {{net_remove_player_state, 0}, 43u, {net_remove_player_provider, 0}, 0u, 1, 1},
};
enum NetRemovePlayerCalled : uint8_t { net_remove_player_calls_request };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct NetRemovePlayerCall {
    NetRemovePlayerCalled called{};
    uint8_t argument_count{};
    NetRemovePlayerRef arguments[2]{};
    NetRemovePlayerRef result{};
};
inline constexpr NetRemovePlayerCall net_remove_player_calls[] = {
    {net_remove_player_calls_request, 2, {{net_remove_player_provider, 0}, {-1, 41}}, {-1, 0}},
    {net_remove_player_calls_request, 2, {{net_remove_player_provider, 0}, {-1, 43}}, {-1, 2289500310}},
};
// End of reference cases kvxxvjqkjs.

// Reference cases, generated: set jxwvswnmky, 3 cases. Do not edit by hand.
enum NetGetPlayerNameBuffer : int8_t { net_get_player_name_state, net_get_player_name_provider, net_get_player_name_methods, net_get_player_name_names_out, net_get_player_name_capacity };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct NetGetPlayerNameRef {
    int8_t buffer{};
    int64_t offset{};
};
struct NetGetPlayerNameCase {
    NetGetPlayerNameRef session{};
    uint32_t player{};
    NetGetPlayerNameRef names{};
    NetGetPlayerNameRef length{};
    NetGetPlayerNameRef state_active{};
    uint32_t capacity_size{};
    uint32_t result{};
    /// Index into net_get_player_name_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into net_get_player_name_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr NetGetPlayerNameCase net_get_player_name_cases[] = {
    {{net_get_player_name_state, 0}, 41u, {net_get_player_name_names_out, 0}, {net_get_player_name_capacity, 0}, {-1, 0}, 64u, 2289500480u, 0, 0, 0, 0},
    {{net_get_player_name_state, 0}, 41u, {net_get_player_name_names_out, 0}, {net_get_player_name_capacity, 0}, {net_get_player_name_provider, 0}, 64u, 0u, 0, 14, 0, 1},
    {{net_get_player_name_state, 0}, 43u, {net_get_player_name_names_out, 0}, {net_get_player_name_capacity, 0}, {net_get_player_name_provider, 0}, 64u, 2289500310u, 14, 0, 1, 1},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct NetGetPlayerNameChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr NetGetPlayerNameChange net_get_player_name_changes[] = {
    {net_get_player_name_names_out, 16, 0x52},
    {net_get_player_name_names_out, 17, 0x6f},
    {net_get_player_name_names_out, 18, 0x6f},
    {net_get_player_name_names_out, 19, 0x6b},
    {net_get_player_name_names_out, 21, 0x44},
    {net_get_player_name_names_out, 22, 0x61},
    {net_get_player_name_names_out, 23, 0x72},
    {net_get_player_name_names_out, 24, 0x6b},
    {net_get_player_name_names_out, 25, 0x20},
    {net_get_player_name_names_out, 26, 0x52},
    {net_get_player_name_names_out, 27, 0x6f},
    {net_get_player_name_names_out, 28, 0x6f},
    {net_get_player_name_names_out, 29, 0x6b},
    {net_get_player_name_capacity, 0, 0x1f},
};
enum NetGetPlayerNameCalled : uint8_t { net_get_player_name_calls_request };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct NetGetPlayerNameCall {
    NetGetPlayerNameCalled called{};
    uint8_t argument_count{};
    NetGetPlayerNameRef arguments[4]{};
    NetGetPlayerNameRef result{};
};
inline constexpr NetGetPlayerNameCall net_get_player_name_calls[] = {
    {net_get_player_name_calls_request, 4, {{net_get_player_name_provider, 0}, {-1, 41}, {net_get_player_name_names_out, 0}, {net_get_player_name_capacity, 0}}, {-1, 0}},
    {net_get_player_name_calls_request, 4, {{net_get_player_name_provider, 0}, {-1, 43}, {net_get_player_name_names_out, 0}, {net_get_player_name_capacity, 0}}, {-1, 2289500310}},
};
// End of reference cases jxwvswnmky.

// Reference cases, generated: set wnjzgvwtrw, 2 cases. Do not edit by hand.
enum NetSetPlayerNameBuffer : int8_t { net_set_player_name_state, net_set_player_name_provider, net_set_player_name_methods, net_set_player_name_names_in, net_set_player_name_brief, net_set_player_name_full };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct NetSetPlayerNameRef {
    int8_t buffer{};
    int64_t offset{};
};
struct NetSetPlayerNameCase {
    NetSetPlayerNameRef session{};
    uint32_t player{};
    NetSetPlayerNameRef names{};
    uint32_t flags{};
    NetSetPlayerNameRef state_active{};
    uint32_t names_in_size{};
    NetSetPlayerNameRef names_in_short_name{};
    NetSetPlayerNameRef names_in_long_name{};
    uint8_t brief_text[12]{};
    uint8_t full_text[12]{};
    uint32_t result{};
    /// Index into net_set_player_name_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr NetSetPlayerNameCase net_set_player_name_cases[] = {
    {{net_set_player_name_state, 0}, 41u, {net_set_player_name_names_in, 0}, 0u, {net_set_player_name_provider, 0}, 16u, {net_set_player_name_brief, 0}, {net_set_player_name_full, 0}, {78u, 101u, 119u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {78u, 101u, 119u, 32u, 78u, 97u, 109u, 101u, 0u, 0u, 0u, 0u}, 0u, 0, 1},
    {{net_set_player_name_state, 0}, 43u, {net_set_player_name_names_in, 0}, 0u, {net_set_player_name_provider, 0}, 16u, {net_set_player_name_brief, 0}, {net_set_player_name_full, 0}, {78u, 101u, 119u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {78u, 101u, 119u, 32u, 78u, 97u, 109u, 101u, 0u, 0u, 0u, 0u}, 2289500310u, 1, 1},
};
enum NetSetPlayerNameCalled : uint8_t { net_set_player_name_calls_request };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct NetSetPlayerNameCall {
    NetSetPlayerNameCalled called{};
    uint8_t argument_count{};
    NetSetPlayerNameRef arguments[4]{};
    NetSetPlayerNameRef result{};
};
inline constexpr NetSetPlayerNameCall net_set_player_name_calls[] = {
    {net_set_player_name_calls_request, 4, {{net_set_player_name_provider, 0}, {-1, 41}, {net_set_player_name_names_in, 0}, {-1, 0}}, {-1, 0}},
    {net_set_player_name_calls_request, 4, {{net_set_player_name_provider, 0}, {-1, 43}, {net_set_player_name_names_in, 0}, {-1, 0}}, {-1, 2289500310}},
};
// End of reference cases wnjzgvwtrw.

// Reference cases, generated: set rtmzxrzpsy, 2 cases. Do not edit by hand.
enum NetSetPlayerDataBuffer : int8_t { net_set_player_data_state, net_set_player_data_provider, net_set_player_data_methods, net_set_player_data_payload };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct NetSetPlayerDataRef {
    int8_t buffer{};
    int64_t offset{};
};
struct NetSetPlayerDataCase {
    NetSetPlayerDataRef session{};
    uint32_t player{};
    NetSetPlayerDataRef source{};
    uint32_t size{};
    NetSetPlayerDataRef state_active{};
    uint8_t payload_content[4]{};
    uint32_t result{};
    /// Index into net_set_player_data_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr NetSetPlayerDataCase net_set_player_data_cases[] = {
    {{net_set_player_data_state, 0}, 41u, {net_set_player_data_payload, 0}, 4u, {net_set_player_data_provider, 0}, {18u, 52u, 86u, 120u}, 1u, 0, 1},
    {{net_set_player_data_state, 0}, 43u, {net_set_player_data_payload, 0}, 4u, {net_set_player_data_provider, 0}, {18u, 52u, 86u, 120u}, 0u, 1, 1},
};
enum NetSetPlayerDataCalled : uint8_t { net_set_player_data_calls_request };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct NetSetPlayerDataCall {
    NetSetPlayerDataCalled called{};
    uint8_t argument_count{};
    NetSetPlayerDataRef arguments[5]{};
    NetSetPlayerDataRef result{};
};
inline constexpr NetSetPlayerDataCall net_set_player_data_calls[] = {
    {net_set_player_data_calls_request, 5, {{net_set_player_data_provider, 0}, {-1, 41}, {net_set_player_data_payload, 0}, {-1, 4}, {-1, 2}}, {-1, 0}},
    {net_set_player_data_calls_request, 5, {{net_set_player_data_provider, 0}, {-1, 43}, {net_set_player_data_payload, 0}, {-1, 4}, {-1, 2}}, {-1, 2289500310}},
};
// End of reference cases rtmzxrzpsy.

// Reference cases, generated: set gygrpvszvx, 3 cases. Do not edit by hand.
enum NetGetPlayerDataBuffer : int8_t { net_get_player_data_state, net_get_player_data_provider, net_get_player_data_methods, net_get_player_data_payload, net_get_player_data_capacity };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct NetGetPlayerDataRef {
    int8_t buffer{};
    int64_t offset{};
};
struct NetGetPlayerDataCase {
    NetGetPlayerDataRef session{};
    uint32_t player{};
    NetGetPlayerDataRef dest{};
    NetGetPlayerDataRef length{};
    NetGetPlayerDataRef state_active{};
    uint32_t capacity_size{};
    uint32_t result{};
    /// Index into net_get_player_data_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into net_get_player_data_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr NetGetPlayerDataCase net_get_player_data_cases[] = {
    {{net_get_player_data_state, 0}, 41u, {net_get_player_data_payload, 0}, {net_get_player_data_capacity, 0}, {-1, 0}, 8u, 0u, 0, 0, 0, 0},
    {{net_get_player_data_state, 0}, 41u, {net_get_player_data_payload, 0}, {net_get_player_data_capacity, 0}, {net_get_player_data_provider, 0}, 8u, 1u, 0, 5, 0, 1},
    {{net_get_player_data_state, 0}, 43u, {net_get_player_data_payload, 0}, {net_get_player_data_capacity, 0}, {net_get_player_data_provider, 0}, 8u, 0u, 5, 0, 1, 1},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct NetGetPlayerDataChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr NetGetPlayerDataChange net_get_player_data_changes[] = {
    {net_get_player_data_payload, 0, 0x12},
    {net_get_player_data_payload, 1, 0x34},
    {net_get_player_data_payload, 2, 0x56},
    {net_get_player_data_payload, 3, 0x78},
    {net_get_player_data_capacity, 0, 0x04},
};
enum NetGetPlayerDataCalled : uint8_t { net_get_player_data_calls_request };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct NetGetPlayerDataCall {
    NetGetPlayerDataCalled called{};
    uint8_t argument_count{};
    NetGetPlayerDataRef arguments[5]{};
    NetGetPlayerDataRef result{};
};
inline constexpr NetGetPlayerDataCall net_get_player_data_calls[] = {
    {net_get_player_data_calls_request, 5, {{net_get_player_data_provider, 0}, {-1, 41}, {net_get_player_data_payload, 0}, {net_get_player_data_capacity, 0}, {-1, 0}}, {-1, 0}},
    {net_get_player_data_calls_request, 5, {{net_get_player_data_provider, 0}, {-1, 43}, {net_get_player_data_payload, 0}, {net_get_player_data_capacity, 0}, {-1, 0}}, {-1, 2289500310}},
};
// End of reference cases gygrpvszvx.

// Reference cases, generated: set gkvkkjpwwz, 2 cases. Do not edit by hand.
enum NetEnumeratePlayersBuffer : int8_t { net_enumerate_players_state, net_enumerate_players_provider, net_enumerate_players_methods };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct NetEnumeratePlayersRef {
    int8_t buffer{};
    int64_t offset{};
};
struct NetEnumeratePlayersCase {
    NetEnumeratePlayersRef session{};
    uint32_t instance{};
    uint32_t visitor{};
    uint32_t context{};
    uint32_t flags{};
    NetEnumeratePlayersRef state_active{};
    uint32_t result{};
    /// Index into net_enumerate_players_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr NetEnumeratePlayersCase net_enumerate_players_cases[] = {
    {{net_enumerate_players_state, 0}, 0u, 1u, 2u, 0u, {-1, 0}, 2289500480u, 0, 0},
    {{net_enumerate_players_state, 0}, 0u, 1u, 2u, 0u, {net_enumerate_players_provider, 0}, 0u, 0, 1},
};
enum NetEnumeratePlayersCalled : uint8_t { net_enumerate_players_calls_request };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct NetEnumeratePlayersCall {
    NetEnumeratePlayersCalled called{};
    uint8_t argument_count{};
    NetEnumeratePlayersRef arguments[5]{};
    NetEnumeratePlayersRef result{};
};
inline constexpr NetEnumeratePlayersCall net_enumerate_players_calls[] = {
    {net_enumerate_players_calls_request, 5, {{net_enumerate_players_provider, 0}, {-1, 0}, {-1, 1}, {-1, 2}, {-1, 0}}, {-1, 0}},
};
// End of reference cases gkvkkjpwwz.
// clang-format on

/// Reads a terminated name or tag from one case.
const char* text(const uint8_t* bytes) {
    return reinterpret_cast<const char*>(bytes);
}

/// Checks the two fixed-width names and the tag and version words given to player creation.
void check_add_player() {
    // The data argument of each create request, including the rejected request.
    constexpr uint8_t join_blocks[][21]{
        {0x73, 0x77, 0x61, 0x6e, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
         0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x11, 0x00, 0x00, 0x00},
        {0x39, 0x38, 0x37, 0x36, 0x35, 0x34, 0x33, 0x32, 0x31, 0x30, 0x39,
         0x38, 0x37, 0x36, 0x35, 0x34, 0x00, 0xcd, 0xab, 0x54, 0x76},
        {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
         0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x11, 0x00, 0x00, 0x00},
    };
    for (const auto& c : net_add_player_cases) {
        Room room(c.state_active.buffer == net_add_player_provider);
        auto& state = room.state;
        if (state.initialized)
            OA_CHECK(session::session_create_game(&state, "Room", "", 0, 0, 0, 0));
        if (c.call_count &&
            net_add_player_calls[c.first_call].result.offset == dp::result::cant_create_player) {
            room.engine->desc.max_players = 1;
            uint32_t existing{};
            OA_CHECK(session::session_add_player(&state, &existing, "One", "One", "", 17, 0));
        }
        std::array<uint8_t, 32> expected{};
        expected.fill(0xaa);
        std::memset(state.player_long_name, 0xaa, 16);
        std::memset(state.player_short_name, 0xaa, 16);
        apply_changes(
            c,
            net_add_player_changes,
            net_add_player_state,
            expected,
            sizeof(KingdomsNetSession::session_name)
        );
        uint32_t id{};
        const bool created = session::session_add_player(
            &state, &id, text(c.brief_text), text(c.full_text), text(c.tag_text), c.word, c.mark
        );
        OA_CHECK(static_cast<uint8_t>(created) == c.result);
        OA_CHECK(std::memcmp(state.player_long_name, expected.data(), 16) == 0);
        OA_CHECK(std::memcmp(state.player_short_name, expected.data() + 16, 16) == 0);
        if (!created) {
            OA_CHECK(id == 0);
            continue;
        }
        const auto* player = dp::engine_find_player(room.engine.get(), id);
        OA_CHECK(player != nullptr);
        if (!player)
            continue;
        const auto& call = net_add_player_calls[c.first_call];
        OA_CHECK(player->info.data_size == call.arguments[5].offset);
        OA_CHECK(std::memcmp(player->info.data, join_blocks[c.first_call], 21) == 0);
        OA_CHECK(std::strcmp(player->info.short_name, text(c.brief_text)) == 0);
        OA_CHECK(std::strcmp(player->info.long_name, text(c.full_text)) == 0);
    }
}

/// Checks the result and the roster after removing a player.
void check_remove_player() {
    for (const auto& c : net_remove_player_cases) {
        Room room(c.state_active.buffer == net_remove_player_provider);
        room.seat_players();
        const auto result = session::session_remove_player(&room.state, c.player);
        OA_CHECK((result == 0) == c.result);
        if (c.call_count)
            OA_CHECK(result == net_remove_player_calls[c.first_call].result.offset);
        OA_CHECK((dp::engine_find_player(room.engine.get(), 41) == nullptr) == c.result);
        OA_CHECK(dp::engine_find_player(room.engine.get(), 42) != nullptr);
    }
}

/// Checks player data updates and the bytes available to a reader.
void check_player_data() {
    for (const auto& c : net_set_player_data_cases) {
        Room room(true);
        room.seat_players();
        const auto result =
            dp::engine_set_player_data(room.engine.get(), c.player, c.payload_content, c.size);
        const auto& call = net_set_player_data_calls[c.first_call];
        OA_CHECK(result == call.result.offset);
        OA_CHECK((result == 0) == c.result);
        const auto& info = room.engine->players[0].info;
        if (c.result) {
            OA_CHECK(info.data_size == call.arguments[3].offset);
            OA_CHECK(std::memcmp(info.data, c.payload_content, sizeof c.payload_content) == 0);
        } else {
            OA_CHECK(info.data_size == 0);
        }
    }
    for (const auto& c : net_get_player_data_cases) {
        Room room(c.state_active.buffer == net_get_player_data_provider);
        if (room.state.initialized) {
            room.seat_players();
            const uint8_t payload[]{18, 52, 86, 120};
            OA_CHECK(
                dp::engine_set_player_data(room.engine.get(), 41, payload, sizeof payload) == 0
            );
        }
        const auto* player = dp::engine_find_player(room.engine.get(), c.player);
        OA_CHECK((player != nullptr) == c.result);
        if (c.call_count)
            OA_CHECK(
                (player != nullptr) == (net_get_player_data_calls[c.first_call].result.offset == 0)
            );
        if (!player)
            continue;
        std::array<uint8_t, 8> expected{};
        std::array<uint8_t, 4> length{};
        net::store_u32(length.data(), c.capacity_size);
        apply_changes(c, net_get_player_data_changes, net_get_player_data_payload, expected);
        apply_changes(c, net_get_player_data_changes, net_get_player_data_capacity, length);
        OA_CHECK(player->info.data_size == net::load_u32(length.data()));
        OA_CHECK(player->info.data_size <= expected.size());
        if (player->info.data_size <= expected.size())
            OA_CHECK(std::memcmp(player->info.data, expected.data(), player->info.data_size) == 0);
    }
}

/// Checks both names after a rename and on an unknown player.
void check_player_names() {
    for (const auto& c : net_set_player_name_cases) {
        Room room(true);
        room.seat_players();
        const auto status = dp::engine_set_player_name(
            room.engine.get(), c.player, text(c.brief_text), text(c.full_text)
        );
        OA_CHECK(status == c.result);
        OA_CHECK(status == net_set_player_name_calls[c.first_call].result.offset);
        const auto& info = room.engine->players[0].info;
        OA_CHECK(std::strcmp(info.short_name, c.result ? "" : text(c.brief_text)) == 0);
        OA_CHECK(std::strcmp(info.long_name, c.result ? "" : text(c.full_text)) == 0);
    }
    for (const auto& c : net_get_player_name_cases) {
        Room room(c.state_active.buffer == net_get_player_name_provider);
        room.seat_players();
        OA_CHECK(dp::engine_set_player_name(room.engine.get(), 41, "Rook", "Dark Rook") == 0);
        char brief[64]{}, full[64]{};
        const auto result =
            session::session_get_player_name(&room.state, c.player, brief, full, c.capacity_size);
        OA_CHECK(result == c.result);
        if (c.call_count)
            OA_CHECK(result == net_get_player_name_calls[c.first_call].result.offset);
        if (result == 0) {
            std::array<uint8_t, 64> names{};
            std::array<uint8_t, 4> length{};
            net::store_u32(length.data(), c.capacity_size);
            apply_changes(c, net_get_player_name_changes, net_get_player_name_names_out, names);
            apply_changes(c, net_get_player_name_changes, net_get_player_name_capacity, length);
            constexpr size_t header = dp::system_message::name_bytes;
            OA_CHECK(
                header + std::strlen(brief) + std::strlen(full) + 2 == net::load_u32(length.data())
            );
            const std::string_view expected_short(text(names.data() + header));
            OA_CHECK(expected_short == brief);
            OA_CHECK(
                std::string_view(text(names.data() + header + expected_short.size() + 1)) == full
            );
        }
    }
}

/// Checks that only the remote guest reaches the visitor.
void check_roster() {
    for (const auto& c : net_enumerate_players_cases) {
        Room room(c.state_active.buffer == net_enumerate_players_provider);
        room.seat_players();
        std::vector<uint32_t> seen;
        const auto result = session::session_enum_players(
            &room.state,
            [](void* context, uint32_t id) {
                static_cast<std::vector<uint32_t>*>(context)->push_back(id);
            },
            &seen
        );
        OA_CHECK(result == c.result);
        if (c.call_count) {
            OA_CHECK(result == net_enumerate_players_calls[c.first_call].result.offset);
            OA_CHECK(seen == std::vector<uint32_t>{42});
        } else {
            OA_CHECK(seen.empty());
        }
    }
}

} // namespace

int main() {
    OA_CHECK(oa::kingdoms::netgame::transport::not_implemented_session().empty());
    check_initialization();
    check_join();
    check_password();
    check_leave();
    check_delivery_mode();
    for (const auto& c : net_send_packet_cases)
        check_send(c, net_send_packet_calls, false);
    for (const auto& c : net_send_packet_guaranteed_cases)
        check_send(c, net_send_packet_guaranteed_calls, true);
    check_receive();
    check_add_player();
    check_remove_player();
    check_player_data();
    check_player_names();
    check_roster();
    return oa::test::check_exit_status();
}
