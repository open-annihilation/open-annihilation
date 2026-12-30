// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Record routing, temporary delivery modes, loading, unit updates and flying goals.
#include "oa/kingdoms/netgame/records.hpp"

#include "oa/base/bytes.hpp"
#include "oa/base/rand15.hpp"
#include "oa/netgame/transport/wire.hpp"
#include "oa/test/check.hpp"
#include "oa/test/program_end.hpp"
#include "oa/test/reference_cases.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstdint>
#include <cstring>
#include <initializer_list>
#include <iterator>
#include <span>
#include <vector>

#include <string>

namespace {
using namespace oa::kingdoms;
using namespace oa::kingdoms::netgame::records;
using Bytes = std::span<const uint8_t>;

/// Saves a copy before the outgoing record's lifetime ends.
struct PacketCapture {
    std::vector<uint8_t>& bytes;
    uint32_t& sender;

    /// Enables delivery into the capture for one case.
    void bind(RecordSession& session) {
        session.game.send_enable = 1;
        session.queued = true;
        session.hooks.context = this;
        session.hooks.enqueue = [](void* context, uint32_t id, Bytes data) {
            auto& out = *static_cast<PacketCapture*>(context);
            OA_CHECK(out.bytes.empty());
            out.sender = id;
            out.bytes.assign(data.begin(), data.end());
            return 1u;
        };
    }
};

/// Applies the recorded changes to a saved copy, leaving every other byte alone.
template <class T, class Row, class Changes>
T changed(T original, const Row& row, const Changes& changes, int buffer) {
    for (size_t i = 0; i < row.change_count; ++i) {
        const auto& change = changes[row.first_change + i];
        if (change.buffer == buffer) {
            OA_CHECK(change.offset < sizeof original);
            if (change.offset < sizeof original)
                reinterpret_cast<uint8_t*>(&original)[change.offset] = change.value;
        }
    }
    return original;
}

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/netgame/records/tests/cases/delivery_test.txt"
};

enum AdvanceBuffer : int8_t { advance_game, advance_settings, advance_option };

struct AdvanceCase {
    uint16_t game_read{};
    uint16_t game_write{};
    uint32_t game_now{};
    uint32_t game_first{};
    uint32_t game_last{};
    oa::test::Ref settings_options{};
    uint32_t option_delay{};
    oa::test::Ref match{};
    oa::test::Ref config{};
    uint32_t result{};
    /// Index into advance_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& advance_cases = reference_file.cases<AdvanceCase, 10>("advance");
inline const auto& advance_changes = reference_file.changes<5>("advance");

enum BroadcastBuffer : int8_t { broadcast_payload, broadcast_game };

struct BroadcastCase {
    uint32_t sender{};
    oa::test::Ref record{};
    uint32_t size{};
    uint8_t payload_data[4]{};
    uint32_t game_sender_id{};
    uint32_t game_live{};
    uint8_t game_status{};
    uint8_t game_blocked{};
    uint8_t game_enabled{};
    uint32_t game_relay{};
    uint32_t game_live1{};
    uint32_t game_id1{};
    uint32_t game_group1{};
    uint8_t game_status1{};
    uint32_t game_live2{};
    uint32_t game_id2{};
    uint32_t game_group2{};
    uint8_t game_status2{};
    uint32_t game_live3{};
    uint32_t game_id3{};
    uint32_t game_group3{};
    uint8_t game_status3{};
    uint32_t game_live4{};
    uint32_t game_id4{};
    uint32_t game_group4{};
    uint8_t game_status4{};
    uint32_t game_live5{};
    uint32_t game_id5{};
    uint32_t game_group5{};
    uint8_t game_status5{};
    uint32_t game_live9{};
    uint32_t game_id9{};
    uint32_t game_group9{};
    uint8_t game_status9{};
    uint32_t game_live10{};
    uint32_t game_id10{};
    uint32_t game_group10{};
    uint8_t game_status10{};
    oa::test::Ref match{};
    uint32_t queued{};
    uint32_t result{};
    /// Index into broadcast_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum BroadcastCalled : uint8_t {
    broadcast_calls_wire,
    broadcast_calls_record,
    broadcast_calls_datagram,
    broadcast_calls_enqueue,
    broadcast_calls_direct
};

inline const auto& broadcast_cases = reference_file.cases<BroadcastCase, 12>("broadcast");
inline const auto& broadcast_calls = reference_file.calls<BroadcastCalled, 5, 12>("broadcast");

enum DirectBuffer : int8_t { direct_payload };

struct DirectCase {
    uint32_t sender{};
    uint32_t target{};
    oa::test::Ref record{};
    uint32_t size{};
    uint8_t payload_data[4]{};
    uint32_t queued{};
    uint32_t result{};
    /// Index into direct_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum DirectCalled : uint8_t {
    direct_calls_mode,
    direct_calls_flush,
    direct_calls_mode_set,
    direct_calls_send
};

inline const auto& direct_cases = reference_file.cases<DirectCase, 4>("direct");
inline const auto& direct_calls = reference_file.calls<DirectCalled, 4, 14>("direct");

enum GuaranteeBuffer : int8_t { guarantee_payload };

struct GuaranteeCase {
    uint32_t sender{};
    oa::test::Ref record{};
    uint32_t size{};
    uint8_t payload_data[4]{};
    uint32_t queued{};
    uint32_t result{};
    /// Index into guarantee_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum GuaranteeCalled : uint8_t {
    guarantee_calls_mode,
    guarantee_calls_flush,
    guarantee_calls_mode_set,
    guarantee_calls_send
};

inline const auto& guarantee_cases = reference_file.cases<GuaranteeCase, 4>("guarantee");
inline const auto& guarantee_calls = reference_file.calls<GuaranteeCalled, 3, 14>("guarantee");

enum LoadBuffer : int8_t { load_game };

struct LoadCase {
    uint32_t game_live0{};
    uint32_t game_id0{};
    uint8_t game_status0{};
    uint8_t game_progress0{};
    uint32_t game_live1{};
    uint32_t game_id1{};
    uint8_t game_status1{};
    uint8_t game_progress1{};
    uint32_t game_live2{};
    uint32_t game_id2{};
    uint8_t game_status2{};
    uint8_t game_progress2{};
    uint32_t game_live9{};
    uint32_t game_id9{};
    uint8_t game_status9{};
    uint8_t game_progress9{};
    uint32_t game_live10{};
    uint32_t game_id10{};
    uint8_t game_status10{};
    uint8_t game_progress10{};
    oa::test::Ref match{};
    /// Index into load_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into load_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum LoadCalled : uint8_t { load_calls_progress, load_calls_ready, load_calls_broadcast };

using LoadCall = oa::test::Call<LoadCalled, 3>;

inline const auto& load_cases = reference_file.cases<LoadCase, 3>("load");
inline const auto& load_changes = reference_file.changes<6>("load");
inline const auto& load_calls = reference_file.calls<LoadCalled, 3, 12>("load");

enum PositionBuffer : int8_t { position_unit };

struct PositionCase {
    oa::test::Ref mover{};
    int32_t x{};
    int32_t y{};
    int32_t z{};
    uint16_t unit_slot{};
    uint32_t unit_flags{};
    int16_t unit_fx{};
    int16_t unit_fz{};
    /// Index into position_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into position_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum PositionCalled : uint8_t { position_calls_route, position_calls_broadcast };

inline const auto& position_cases = reference_file.cases<PositionCase, 3>("position");
inline const auto& position_changes = reference_file.changes<24>("position");
inline const auto& position_calls = reference_file.calls<PositionCalled, 3, 6>("position");

enum RenameUnitBuffer : int8_t {
    rename_unit_unit,
    rename_unit_seat,
    rename_unit_text,
    rename_unit_stored
};

struct RenameUnitCase {
    oa::test::Ref subject{};
    oa::test::Ref label{};
    uint8_t announce{};
    uint16_t unit_slot{};
    uint32_t unit_old{};
    oa::test::Ref unit_owner{};
    uint32_t seat_id{};
    uint8_t text_letters[40]{};
    /// Index into rename_unit_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into rename_unit_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum RenameUnitCalled : uint8_t {
    rename_unit_calls_release,
    rename_unit_calls_allocate,
    rename_unit_calls_broadcast
};

inline const auto& rename_unit_cases = reference_file.cases<RenameUnitCase, 5>("rename_unit");
inline const auto& rename_unit_changes = reference_file.changes<88>("rename_unit");
inline const auto& rename_unit_calls = reference_file.calls<RenameUnitCalled, 3, 12>("rename_unit");

enum TableBuffer : int8_t { table_game };

struct TableCase {
    oa::test::Ref messages{};
    uint32_t game_stamp{};
    uint32_t game_capacity{};
    uint32_t game_packet{};
    uint32_t size2{};
    uint32_t phase2{};
    uint32_t size3{};
    uint32_t phase3{};
    uint32_t size4{};
    uint32_t phase4{};
    uint32_t size5{};
    uint32_t phase5{};
    uint32_t size6{};
    uint32_t phase6{};
    uint32_t size7{};
    uint32_t phase7{};
    uint32_t size8{};
    uint32_t phase8{};
    uint32_t size9{};
    uint32_t phase9{};
    uint32_t size10{};
    uint32_t phase10{};
    uint32_t size11{};
    uint32_t phase11{};
    uint32_t size12{};
    uint32_t phase12{};
    uint32_t size13{};
    uint32_t phase13{};
    uint32_t size14{};
    uint32_t phase14{};
    uint32_t size15{};
    uint32_t phase15{};
    uint32_t size16{};
    uint32_t phase16{};
    uint32_t size17{};
    uint32_t phase17{};
    uint32_t size18{};
    uint32_t phase18{};
    uint32_t size19{};
    uint32_t phase19{};
    uint32_t size20{};
    uint32_t phase20{};
    uint32_t size21{};
    uint32_t phase21{};
    uint32_t size22{};
    uint32_t phase22{};
    uint32_t size23{};
    uint32_t phase23{};
    uint32_t size24{};
    uint32_t phase24{};
    uint32_t size25{};
    uint32_t phase25{};
    uint32_t size26{};
    uint32_t phase26{};
    uint32_t size27{};
    uint32_t phase27{};
    uint32_t size28{};
    uint32_t phase28{};
    uint32_t size29{};
    uint32_t phase29{};
    uint32_t size30{};
    uint32_t phase30{};
    uint32_t size31{};
    uint32_t phase31{};
    uint32_t size32{};
    uint32_t phase32{};
    uint32_t size33{};
    uint32_t phase33{};
    uint32_t size34{};
    uint32_t phase34{};
    uint32_t size35{};
    uint32_t phase35{};
    uint32_t size36{};
    uint32_t phase36{};
    uint32_t size37{};
    uint32_t phase37{};
    uint32_t size38{};
    uint32_t phase38{};
    uint32_t size39{};
    uint32_t phase39{};
    uint32_t size40{};
    uint32_t phase40{};
    uint32_t size41{};
    uint32_t phase41{};
    uint32_t size42{};
    uint32_t phase42{};
    uint32_t size43{};
    uint32_t phase43{};
    uint32_t size44{};
    uint32_t phase44{};
    uint32_t size45{};
    uint32_t phase45{};
    uint32_t size46{};
    uint32_t phase46{};
    uint8_t result{};
    bool size2_written{};
    uint32_t size2_after{};
    bool phase2_written{};
    uint32_t phase2_after{};
    bool size3_written{};
    uint32_t size3_after{};
    bool phase3_written{};
    uint32_t phase3_after{};
    bool size4_written{};
    uint32_t size4_after{};
    bool phase4_written{};
    uint32_t phase4_after{};
    bool size5_written{};
    uint32_t size5_after{};
    bool phase5_written{};
    uint32_t phase5_after{};
    bool size6_written{};
    uint32_t size6_after{};
    bool phase6_written{};
    uint32_t phase6_after{};
    bool size7_written{};
    uint32_t size7_after{};
    bool phase7_written{};
    uint32_t phase7_after{};
    bool size8_written{};
    uint32_t size8_after{};
    bool phase8_written{};
    uint32_t phase8_after{};
    bool size9_written{};
    uint32_t size9_after{};
    bool phase9_written{};
    uint32_t phase9_after{};
    bool size10_written{};
    uint32_t size10_after{};
    bool phase10_written{};
    uint32_t phase10_after{};
    bool size11_written{};
    uint32_t size11_after{};
    bool phase11_written{};
    uint32_t phase11_after{};
    bool size12_written{};
    uint32_t size12_after{};
    bool phase12_written{};
    uint32_t phase12_after{};
    bool size13_written{};
    uint32_t size13_after{};
    bool phase13_written{};
    uint32_t phase13_after{};
    bool size14_written{};
    uint32_t size14_after{};
    bool phase14_written{};
    uint32_t phase14_after{};
    bool size15_written{};
    uint32_t size15_after{};
    bool phase15_written{};
    uint32_t phase15_after{};
    bool size16_written{};
    uint32_t size16_after{};
    bool phase16_written{};
    uint32_t phase16_after{};
    bool size17_written{};
    uint32_t size17_after{};
    bool phase17_written{};
    uint32_t phase17_after{};
    bool size18_written{};
    uint32_t size18_after{};
    bool phase18_written{};
    uint32_t phase18_after{};
    bool size19_written{};
    uint32_t size19_after{};
    bool phase19_written{};
    uint32_t phase19_after{};
    bool size20_written{};
    uint32_t size20_after{};
    bool phase20_written{};
    uint32_t phase20_after{};
    bool size21_written{};
    uint32_t size21_after{};
    bool phase21_written{};
    uint32_t phase21_after{};
    bool size22_written{};
    uint32_t size22_after{};
    bool phase22_written{};
    uint32_t phase22_after{};
    bool size23_written{};
    uint32_t size23_after{};
    bool phase23_written{};
    uint32_t phase23_after{};
    bool size24_written{};
    uint32_t size24_after{};
    bool phase24_written{};
    uint32_t phase24_after{};
    bool size25_written{};
    uint32_t size25_after{};
    bool phase25_written{};
    uint32_t phase25_after{};
    bool size26_written{};
    uint32_t size26_after{};
    bool phase26_written{};
    uint32_t phase26_after{};
    bool size27_written{};
    uint32_t size27_after{};
    bool phase27_written{};
    uint32_t phase27_after{};
    bool size28_written{};
    uint32_t size28_after{};
    bool phase28_written{};
    uint32_t phase28_after{};
    bool size29_written{};
    uint32_t size29_after{};
    bool phase29_written{};
    uint32_t phase29_after{};
    bool size30_written{};
    uint32_t size30_after{};
    bool phase30_written{};
    uint32_t phase30_after{};
    bool size31_written{};
    uint32_t size31_after{};
    bool phase31_written{};
    uint32_t phase31_after{};
    bool size32_written{};
    uint32_t size32_after{};
    bool phase32_written{};
    uint32_t phase32_after{};
    bool size33_written{};
    uint32_t size33_after{};
    bool phase33_written{};
    uint32_t phase33_after{};
    bool size34_written{};
    uint32_t size34_after{};
    bool phase34_written{};
    uint32_t phase34_after{};
    bool size35_written{};
    uint32_t size35_after{};
    bool phase35_written{};
    uint32_t phase35_after{};
    bool size36_written{};
    uint32_t size36_after{};
    bool phase36_written{};
    uint32_t phase36_after{};
    bool size37_written{};
    uint32_t size37_after{};
    bool phase37_written{};
    uint32_t phase37_after{};
    bool size38_written{};
    uint32_t size38_after{};
    bool phase38_written{};
    uint32_t phase38_after{};
    bool size39_written{};
    uint32_t size39_after{};
    bool phase39_written{};
    uint32_t phase39_after{};
    bool size40_written{};
    uint32_t size40_after{};
    bool phase40_written{};
    uint32_t phase40_after{};
    bool size41_written{};
    uint32_t size41_after{};
    bool phase41_written{};
    uint32_t phase41_after{};
    bool size42_written{};
    uint32_t size42_after{};
    bool phase42_written{};
    uint32_t phase42_after{};
    bool size43_written{};
    uint32_t size43_after{};
    bool phase43_written{};
    uint32_t phase43_after{};
    bool size44_written{};
    uint32_t size44_after{};
    bool phase44_written{};
    uint32_t phase44_after{};
    bool size45_written{};
    uint32_t size45_after{};
    bool phase45_written{};
    uint32_t phase45_after{};
    bool size46_written{};
    uint32_t size46_after{};
    bool phase46_written{};
    uint32_t phase46_after{};
    /// Index into table_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into table_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum TableCalled : uint8_t { table_calls_tick, table_calls_allocate };

inline const auto& table_cases = reference_file.cases<TableCase, 2>("table");
inline const auto& table_changes = reference_file.changes<7>("table");
inline const auto& table_calls = reference_file.calls<TableCalled, 2, 4>("table");

enum UnreliableBuffer : int8_t { unreliable_payload };

struct UnreliableCase {
    uint32_t sender{};
    oa::test::Ref record{};
    uint32_t size{};
    uint8_t payload_data[4]{};
    uint32_t queued{};
    uint32_t result{};
    /// Index into unreliable_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum UnreliableCalled : uint8_t {
    unreliable_calls_mode,
    unreliable_calls_flush,
    unreliable_calls_mode_set,
    unreliable_calls_send
};

inline const auto& unreliable_cases = reference_file.cases<UnreliableCase, 4>("unreliable");
inline const auto& unreliable_calls = reference_file.calls<UnreliableCalled, 3, 14>("unreliable");

enum ManaDeliveryBuffer : int8_t { mana_delivery_payload };

struct ManaDeliveryCase {
    uint32_t sender{};
    uint32_t target{};
    oa::test::Ref message{};
    uint32_t size{};
    uint8_t payload_data[6]{};
    uint32_t queued{};
    uint32_t result{};
    bool queued_written{};
    uint32_t queued_after{};
    /// Index into mana_delivery_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ManaDeliveryCalled : uint8_t {
    mana_delivery_calls_mode,
    mana_delivery_calls_flush,
    mana_delivery_calls_set,
    mana_delivery_calls_send
};

inline const auto& mana_delivery_cases = reference_file.cases<ManaDeliveryCase, 2>("mana_delivery");
inline const auto& mana_delivery_calls =
    reference_file.calls<ManaDeliveryCalled, 4, 8>("mana_delivery");

/// Checks the sender, destination and delivery mode at each flush and send.
struct ModeLog {
    RecordSession& session;
    Bytes payload;
    uint32_t response{};
    uint32_t sender{};
    uint32_t target{};
    std::vector<std::pair<bool, bool>> events{};

    /// Records whether a channel was flushed or sent and which mode was in effect.
    uint32_t send(uint32_t from, uint32_t to, Bytes bytes) {
        events.emplace_back(false, session.delivery.guaranteed);
        OA_CHECK(std::ranges::equal(payload, bytes));
        sender = from;
        target = to;
        return response;
    }
};

/// Replays the call order, including restores after a failure.
template <class Row, class Call, class Action>
void check_mode(const Row& row, const Call* calls, Action action) {
    KingdomsGame game{};
    RecordSession session{game};
    game.players[0].occupied = 1;
    game.players[0].status = 1;
    game.players[0].directplay_id = row.sender;
    game.send_enable = 1;
    session.queued = row.queued != 0;
    ModeLog log{session, row.payload_data};
    session.hooks.context = &log;
    session.hooks.flush = [](void* context, uint32_t force) {
        auto& state = *static_cast<ModeLog*>(context);
        OA_CHECK(force == 1);
        state.events.emplace_back(true, state.session.delivery.guaranteed);
    };
    session.hooks.directed = [](void* context, uint32_t from, uint32_t to, Bytes data) {
        return static_cast<ModeLog*>(context)->send(from, to, data);
    };
    session.hooks.enqueue = [](void* context, uint32_t from, Bytes data) {
        return static_cast<ModeLog*>(context)->send(from, 0, data);
    };
    session.delivery.backend.context = &log;
    session.hooks.send = [](oa::netgame::session::Session* link,
                            uint32_t from,
                            uint32_t to,
                            const uint8_t* data,
                            uint32_t size) noexcept {
        auto& state = *static_cast<ModeLog*>(link->backend.context);
        OA_CHECK(link == &state.session.delivery);
        return state.send(from, to, {data, size}) ? 0u : 1u;
    };
    std::vector<std::pair<bool, bool>> expected;
    bool mode = false;
    uint32_t sender = 0, target = 0;
    for (size_t i = 0; i < row.call_count; ++i) {
        const auto& call = calls[row.first_call + i];
        switch (static_cast<unsigned>(call.called)) {
        case 0:
            mode = session.delivery.guaranteed = call.result.offset != 0;
            break;
        case 1:
            OA_CHECK(call.arguments[1].offset == 1);
            expected.emplace_back(true, mode);
            break;
        case 2:
            mode = call.arguments[0].offset != 0;
            break;
        case 3:
            sender = static_cast<uint32_t>(call.arguments[0].offset);
            if (call.argument_count == 4)
                target = static_cast<uint32_t>(call.arguments[1].offset);
            OA_CHECK(call.arguments[call.argument_count - 1].offset == row.size);
            log.response = static_cast<uint32_t>(call.result.offset);
            expected.emplace_back(false, mode);
            break;
        }
    }
    OA_CHECK(action(session) == row.result);
    OA_CHECK(log.sender == sender && log.target == target);
    OA_CHECK(log.events == expected);
    OA_CHECK(session.delivery.guaranteed == mode);
}

/// Exercises both existing settings with and without a queue.
void check_modes() {
    for (const auto& c : mana_delivery_cases)
        check_mode(c, mana_delivery_calls, [&](RecordSession& s) {
            return net_send_directed_guaranteed(s, c.sender, c.target, c.payload_data);
        });
    for (const auto& c : direct_cases)
        check_mode(c, direct_calls, [&](RecordSession& s) {
            return net_send_directed_unguaranteed(s, c.sender, c.target, c.payload_data);
        });
    for (const auto& c : guarantee_cases)
        check_mode(c, guarantee_calls, [&](RecordSession& s) {
            return net_broadcast_guaranteed(s, c.sender, c.payload_data);
        });
    for (const auto& c : unreliable_cases)
        check_mode(c, unreliable_calls, [&](RecordSession& s) {
            return net_broadcast_unguaranteed(s, c.sender, c.payload_data);
        });
}

/// Checks raw, queued and directed delivery, including counters on a successful raw send.
void check_broadcast() {
    for (const auto& c : broadcast_cases) {
        KingdomsGame game{};
        RecordSession session{game};
        session.queued = c.queued != 0;
        session.relay = c.game_relay != 0;
        game.send_enable = c.game_enabled;
        auto seat = [&](size_t i, uint32_t live, uint32_t id, uint32_t group, uint8_t status) {
            auto& player = game.players[i];
            player.occupied = live;
            player.directplay_id = id;
            player.group = group;
            player.status = status;
        };
        seat(0, c.game_live, c.game_sender_id, 0, c.game_status);
        game.players[0].send_block = c.game_blocked;
        seat(1, c.game_live1, c.game_id1, c.game_group1, c.game_status1);
        seat(2, c.game_live2, c.game_id2, c.game_group2, c.game_status2);
        seat(3, c.game_live3, c.game_id3, c.game_group3, c.game_status3);
        seat(4, c.game_live4, c.game_id4, c.game_group4, c.game_status4);
        seat(5, c.game_live5, c.game_id5, c.game_group5, c.game_status5);
        seat(9, c.game_live9, c.game_id9, c.game_group9, c.game_status9);
        seat(10, c.game_live10, c.game_id10, c.game_group10, c.game_status10);

        struct Delivery {
            const BroadcastCase& row;
            uint32_t next{};

            /// Verifies each outgoing datagram before returning its delivery result.
            uint32_t take(BroadcastCalled kind, uint32_t from, uint32_t to, Bytes bytes) {
                OA_CHECK(next < row.call_count);
                if (next >= row.call_count)
                    return 0;
                const auto& call = broadcast_calls[row.first_call + next++];
                OA_CHECK(call.called == kind);
                const size_t start = kind == broadcast_calls_direct ? 0 : 1;
                OA_CHECK(call.arguments[start].offset == from);
                if (kind != broadcast_calls_enqueue)
                    OA_CHECK(call.arguments[start + 1].offset == to);
                OA_CHECK(call.arguments[start + 2].buffer == broadcast_payload);
                OA_CHECK(static_cast<size_t>(call.arguments[start + 3].offset) == bytes.size());
                OA_CHECK(std::ranges::equal(bytes, row.payload_data));
                return static_cast<uint32_t>(call.result.offset);
            }
        } delivery{c};

        session.hooks.context = session.delivery.backend.context = &delivery;
        session.hooks.send = [](oa::netgame::session::Session* link,
                                uint32_t from,
                                uint32_t to,
                                const uint8_t* data,
                                uint32_t size) noexcept {
            OA_CHECK(!link->guaranteed);
            return static_cast<Delivery*>(link->backend.context)
                ->take(broadcast_calls_wire, from, to, {data, size});
        };
        session.hooks.directed = [](void* ctx, uint32_t from, uint32_t to, Bytes data) {
            return static_cast<Delivery*>(ctx)->take(broadcast_calls_direct, from, to, data);
        };
        session.hooks.enqueue = [](void* ctx, uint32_t from, Bytes data) {
            return static_cast<Delivery*>(ctx)->take(broadcast_calls_enqueue, from, 0, data);
        };
        const auto before = game;
        OA_CHECK(net_broadcast_record(session, c.sender, c.payload_data) == c.result);
        OA_CHECK(std::memcmp(&before, &game, sizeof game) == 0);
        oa::netgame::TrafficStats expected{};
        for (; delivery.next < c.call_count; ++delivery.next) {
            const auto& call = broadcast_calls[c.first_call + delivery.next];
            const auto& a = call.arguments;
            if (call.called == broadcast_calls_record) {
                const auto type = static_cast<uint8_t>(a[0].offset);
                OA_CHECK(a[2].offset == 1);
                expected.channel_records[1] = expected.record_count[type][1] = 1;
                expected.channel_bytes[1] = expected.record_bytes[type][1] =
                    static_cast<uint32_t>(a[1].offset);
            } else {
                OA_CHECK(call.called == broadcast_calls_datagram && a[2].offset == 1);
                expected.sent_datagrams = 1;
                expected.sent_bytes = static_cast<uint32_t>(a[0].offset);
                expected.condensed_bytes = static_cast<uint32_t>(a[1].offset);
            }
        }
        OA_CHECK(std::memcmp(&session.traffic, &expected, sizeof expected) == 0);
    }
}

/// Checks strict tick expiry, wraparound, an empty ring and the final slot.
void check_ring() {
    for (const auto& c : advance_cases) {
        KingdomsGame game{};
        game.ring_read = c.game_read;
        game.ring_write = c.game_write;
        game.sim_tick = c.game_now;
        game.messages[0].tick = c.game_first;
        game.messages[29].tick = c.game_last;
        const auto expected = changed(game, c, advance_changes, advance_game);
        OA_CHECK(net_advance_message_ring(game, c.option_delay) == c.result);
        OA_CHECK(std::memcmp(&game, &expected, sizeof game) == 0);
    }
}

/// Checks both table lookups through the shared transport and identifies the additional setup.
void check_layout() {
    const auto numbers = kingdoms_record_layout();
    oa::netgame::RecordLayout layout{};
    layout.first_type = numbers.first_type;
    layout.last_type = numbers.last_type;
    layout.self_sized_first = numbers.self_sized_first;
    layout.self_sized_last = numbers.self_sized_last;
    std::ranges::copy(numbers.length, layout.length);
    std::ranges::copy(numbers.phase, layout.phase);
    for (const auto& c : table_cases) {
        const uint32_t sizes[] = {
            c.size2_after,  c.size3_after,  c.size4_after,  c.size5_after,  c.size6_after,
            c.size7_after,  c.size8_after,  c.size9_after,  c.size10_after, c.size11_after,
            c.size12_after, c.size13_after, c.size14_after, c.size15_after, c.size16_after,
            c.size17_after, c.size18_after, c.size19_after, c.size20_after, c.size21_after,
            c.size22_after, c.size23_after, c.size24_after, c.size25_after, c.size26_after,
            c.size27_after, c.size28_after, c.size29_after, c.size30_after, c.size31_after,
            c.size32_after, c.size33_after, c.size34_after, c.size35_after, c.size36_after,
            c.size37_after, c.size38_after, c.size39_after, c.size40_after, c.size41_after,
            c.size42_after, c.size43_after, c.size44_after, c.size45_after, c.size46_after
        };
        const uint32_t phases[] = {
            c.phase2_after,  c.phase3_after,  c.phase4_after,  c.phase5_after,  c.phase6_after,
            c.phase7_after,  c.phase8_after,  c.phase9_after,  c.phase10_after, c.phase11_after,
            c.phase12_after, c.phase13_after, c.phase14_after, c.phase15_after, c.phase16_after,
            c.phase17_after, c.phase18_after, c.phase19_after, c.phase20_after, c.phase21_after,
            c.phase22_after, c.phase23_after, c.phase24_after, c.phase25_after, c.phase26_after,
            c.phase27_after, c.phase28_after, c.phase29_after, c.phase30_after, c.phase31_after,
            c.phase32_after, c.phase33_after, c.phase34_after, c.phase35_after, c.phase36_after,
            c.phase37_after, c.phase38_after, c.phase39_after, c.phase40_after, c.phase41_after,
            c.phase42_after, c.phase43_after, c.phase44_after, c.phase45_after, c.phase46_after
        };
        for (uint8_t i = 2; i <= 46; ++i) {
            OA_CHECK(oa::netgame::layout_table_length(&layout, i) == sizes[i - 2]);
            OA_CHECK(oa::netgame::layout_phase(&layout, i) == phases[i - 2]);
        }
        const auto expected = changed(KingdomsGame{}, c, table_changes, table_game);
        OA_CHECK(c.call_count == 2);
        OA_CHECK(expected.ping_stamp == 4321);
        OA_CHECK(expected.receive_capacity == 8192);
        OA_CHECK(expected.packet_buffer == c.result);
        OA_CHECK(table_calls[c.first_call + 1].arguments[1].offset == 8192);
    }
}

/// Checks progress and ready as bytes, including a false low byte with other bits set.
void check_load() {
    constexpr uint8_t packets[][3] = {{0x26, 0x63, 0x00}, {0x26, 0x00, 0x01}, {0x26, 0x64, 0x01}};
    size_t index = 0;
    for (const auto& c : load_cases) {
        KingdomsGame game{};
        auto seat = [&](size_t i, uint32_t live, uint32_t id, uint8_t status, uint8_t progress) {
            auto& p = game.players[i];
            p.occupied = live;
            p.directplay_id = id;
            p.status = status;
            p.load_state = progress;
        };
        seat(0, c.game_live0, c.game_id0, c.game_status0, c.game_progress0);
        seat(1, c.game_live1, c.game_id1, c.game_status1, c.game_progress1);
        seat(2, c.game_live2, c.game_id2, c.game_status2, c.game_progress2);
        seat(9, c.game_live9, c.game_id9, c.game_status9, c.game_progress9);
        seat(10, c.game_live10, c.game_id10, c.game_status10, c.game_progress10);
        game.send_enable = 1;
        RecordSession session{game};

        struct Loading {
            const LoadCall* call;
            Bytes bytes;
        } load{load_calls + c.first_call, packets[index++]};

        session.hooks.context = &load;
        session.hooks.progress = [](void* context) {
            const auto& call = *static_cast<Loading*>(context)->call++;
            OA_CHECK(call.called == load_calls_progress);
            return static_cast<uint8_t>(call.result.offset);
        };
        session.hooks.ready = [](void* context, oa_ref32 mission) {
            const auto& call = *static_cast<Loading*>(context)->call++;
            OA_CHECK(call.called == load_calls_ready && call.arguments[0].offset == mission);
            return static_cast<uint8_t>(call.result.offset);
        };
        session.queued = true;
        session.hooks.enqueue = [](void* context, uint32_t sender, Bytes data) {
            auto& out = *static_cast<Loading*>(context);
            const auto& call = *out.call++;
            OA_CHECK(call.called == load_calls_broadcast && sender == call.arguments[0].offset);
            OA_CHECK(data.size() == static_cast<size_t>(call.arguments[2].offset));
            OA_CHECK(std::ranges::equal(data, out.bytes));
            return static_cast<uint32_t>(call.result.offset);
        };
        const auto expected = changed(game, c, load_changes, load_game);
        net_broadcast_load_state(session);
        OA_CHECK(load.call == load_calls + c.first_call + c.call_count);
        OA_CHECK(std::memcmp(&game, &expected, sizeof game) == 0);
    }
}

/// Compares all coordinates on the unit and on the wire, including the absent slot.
void check_position() {
    constexpr uint8_t packets[][15] = {
        {0x29, 0x23, 0x01, 0xeb, 0x00, 0x00, 0x00, 0x93, 0xff, 0xff, 0xff, 0xa5, 0x02, 0x00, 0x00},
        {0x29, 0x00, 0x00, 0xeb, 0x00, 0x00, 0x00, 0x93, 0xff, 0xff, 0xff, 0xa5, 0x02, 0x00, 0x00},
        {0x29, 0x00, 0x00, 0xeb, 0x00, 0x00, 0x00, 0x93, 0xff, 0xff, 0xff, 0xa5, 0x02, 0x00, 0x00}
    };
    size_t index = 0;
    for (const auto& c : position_cases) {
        KingdomsGame game{};
        auto& player = game.players[9];
        player.occupied = 1;
        player.directplay_id = static_cast<uint32_t>(position_calls[c.first_call].result.offset);
        player.status = 2;
        RecordSession session{game};
        std::vector<uint8_t> bytes;
        uint32_t sender{};
        PacketCapture capture{bytes, sender};
        capture.bind(session);
        KingdomsUnit unit{};
        unit.slot_index = c.unit_slot;
        unit.flags = c.unit_flags;
        unit.footprint_x = c.unit_fx;
        unit.footprint_z = c.unit_fz;
        const auto expected = changed(unit, c, position_changes, position_unit);
        net_send_unit_position(session, unit, c.x, c.y, c.z, {}, {});
        OA_CHECK(std::memcmp(&unit, &expected, sizeof unit) == 0);
        OA_CHECK(c.call_count == 2);
        const auto& call = position_calls[c.first_call + 1];
        OA_CHECK(sender == call.arguments[0].offset && call.arguments[2].offset == 15);
        OA_CHECK(std::ranges::equal(bytes, packets[index]));
        ++index;
    }
}

/// Checks replacement, empty text, truncation and the optional name announcement.
void check_names() {
    const std::vector<uint8_t> packets[] = {
        {0x0a, 0x01, 0x02, 0x53, 0x77, 0x69, 0x66, 0x74, 0x00, 0x00, 0x00, 0x00,
         0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
         0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00},
        {},
        {0x0a, 0x01, 0x02, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
         0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
         0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00},
        {0x0a, 0x01, 0x02, 0x31, 0x32, 0x33, 0x34, 0x35, 0x36, 0x37, 0x38, 0x39,
         0x30, 0x31, 0x32, 0x33, 0x34, 0x35, 0x36, 0x37, 0x38, 0x39, 0x30, 0x31,
         0x32, 0x33, 0x34, 0x35, 0x36, 0x37, 0x38, 0x39, 0x30, 0x31, 0x00},
        {0x0a, 0x01, 0x02, 0x61, 0x62, 0x63, 0x64, 0x65, 0x66, 0x67, 0x68, 0x69,
         0x6a, 0x6b, 0x6c, 0x6d, 0x6e, 0x6f, 0x70, 0x71, 0x72, 0x73, 0x74, 0x75,
         0x76, 0x77, 0x78, 0x79, 0x7a, 0x30, 0x31, 0x32, 0x33, 0x34, 0x00}
    };
    size_t index = 0;
    for (const auto& c : rename_unit_cases) {
        KingdomsGame game{};
        auto& player = game.players[2];
        player.occupied = 1;
        player.status = 1;
        player.directplay_id = c.seat_id;
        RecordSession session{game};
        std::vector<uint8_t> bytes;
        uint32_t sender{};
        PacketCapture capture{bytes, sender};
        capture.bind(session);
        KingdomsUnit unit{};
        unit.slot_index = c.unit_slot;
        unit.heap_block = c.unit_old;
        unit.seat = 3;
        GivenName names[513]{};
        names[0].length = 13;
        if (c.unit_old == 513)
            names[512].length = 8;
        std::memset(names[512].text, 0xab, sizeof names[512].text);
        const auto expected = changed(names[512], c, rename_unit_changes, rename_unit_stored);
        auto expected_unit = changed(unit, c, rename_unit_changes, rename_unit_unit);
        net_send_unit_name(
            session, unit, names, reinterpret_cast<const char*>(c.text_letters), c.announce
        );
        size_t count = 0;
        for (size_t j = 0; j < c.call_count; ++j) {
            const auto& call = rename_unit_calls[c.first_call + j];
            switch (call.called) {
            case rename_unit_calls_release:
                OA_CHECK(call.arguments[0].offset == c.unit_old);
                break;
            case rename_unit_calls_allocate:
                OA_CHECK(call.result.buffer == rename_unit_stored);
                OA_CHECK(names[512].length == call.arguments[1].offset);
                OA_CHECK(expected_unit.heap_block != 0);
                expected_unit.heap_block = 513;
                break;
            case rename_unit_calls_broadcast:
                ++count;
                OA_CHECK(call.arguments[0].offset == sender);
                OA_CHECK(static_cast<size_t>(call.arguments[2].offset) == bytes.size());
                break;
            }
        }
        OA_CHECK(count == (bytes.empty() ? 0u : 1u));
        OA_CHECK(bytes == packets[index]);
        OA_CHECK(std::memcmp(&expected_unit, &unit, sizeof unit) == 0);
        OA_CHECK(std::memcmp(names[512].text, expected.text, 32) == 0);
        OA_CHECK(names[0].length == (c.unit_old == 1 ? 0 : 13));
        ++index;
    }
}

enum RosterBuffer : int8_t { roster_game, roster_info, roster_stream };

struct RosterCase {
    const char* name{};
    uint32_t game_loaded[10]{};
    uint32_t game_ack[10]{};
    uint32_t game_slots[10]{};
    uint32_t game_ready{};
    uint8_t game_local{};
    uint32_t game_occupied0{};
    uint32_t game_id0{};
    uint16_t game_mark0{};
    uint8_t game_status0{};
    uint8_t game_number0{};
    uint32_t game_occupied1{};
    uint32_t game_id1{};
    uint16_t game_mark1{};
    uint8_t game_status1{};
    uint8_t game_number1{};
    uint32_t game_occupied2{};
    uint32_t game_id2{};
    uint16_t game_mark2{};
    uint8_t game_status2{};
    uint8_t game_number2{};
    uint32_t game_occupied3{};
    uint32_t game_id3{};
    uint16_t game_mark3{};
    uint8_t game_status3{};
    uint8_t game_number3{};
    uint32_t game_occupied9{};
    uint32_t game_id9{};
    uint16_t game_mark9{};
    uint8_t game_status9{};
    uint8_t game_number9{};
    uint32_t game_occupied10{};
    uint32_t game_id10{};
    uint16_t game_mark10{};
    uint8_t game_status10{};
    uint8_t game_number10{};
    uint8_t info_host0{};
    uint8_t info_flags0{};
    uint8_t info_extra0{};
    uint8_t info_host1{};
    uint8_t info_flags1{};
    uint8_t info_extra1{};
    uint8_t info_host2{};
    uint8_t info_flags2{};
    uint8_t info_extra2{};
    uint8_t info_host3{};
    uint8_t info_flags3{};
    uint8_t info_extra3{};
    uint8_t info_host9{};
    uint8_t info_flags9{};
    uint8_t info_extra9{};
    uint8_t info_host10{};
    uint8_t info_sentinel_flags{};
    uint8_t info_extra10{};
    uint32_t stream_state{};
    oa::test::Ref current{};
    uint32_t result{};
    /// Index into roster_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into roster_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum RosterCalled : uint8_t {
    roster_calls_directed,
    roster_calls_broadcast,
    roster_calls_generator
};

inline const auto& roster_cases = reference_file.cases<RosterCase, 25>("roster");
inline const auto& roster_changes = reference_file.changes<285>("roster");
inline const auto& roster_calls = reference_file.calls<RosterCalled, 4, 63>("roster");

/// Captures the order and payload of each outgoing message.
struct RosterDelivery {
    RosterCalled kind{};
    uint32_t sender{};
    uint32_t target{};
    std::vector<uint8_t> bytes{};
    uint32_t seed{};
};

struct RosterFixture {
    KingdomsGame game{};
    KingdomsPlayerInfo setup[11]{};
    uint32_t seed{};
    std::vector<RosterDelivery> messages{};

    /// Creates one named seat and gives it a setup slot.
    void seat(
        uint8_t i,
        uint32_t occupied,
        uint32_t id,
        uint16_t mark,
        uint8_t status,
        uint8_t index,
        uint8_t host,
        uint8_t flags,
        uint8_t extra
    ) {
        auto& player = game.players[i];
        player.occupied = occupied;
        player.directplay_id = id;
        player.load_flag = mark;
        player.status = status;
        player.index = index;
        player.player_info = i + 1u;
        setup[i].host = host;
        setup[i].flags = flags;
        setup[i].flags_hi = extra;
    }
};

/// Resolves the lobby's setup references in the fixture.
RosterHooks roster_hooks(RosterFixture& fixture) {
    RosterHooks hooks{};
    hooks.context = &fixture;
    hooks.player_info = [](void* context, oa_ref32 slot) -> const KingdomsPlayerInfo& {
        const auto& f = *static_cast<RosterFixture*>(context);
        OA_CHECK(slot >= 1 && slot <= 11);
        return f.setup[slot >= 1 && slot <= 11 ? slot - 1 : 0];
    };
    return hooks;
}

/// Checks player changes, cached starts and random draws, including bytes left alone.
void check_roster_case(const RosterCase& c, std::span<const uint8_t> expected_packet) {
    RosterFixture f{};
    f.seed = c.stream_state;
    f.game.send_enable = 1;
    f.game.local_seat = c.game_local;
    StartRoster roster{};
    roster.assigned = c.game_ready;
    for (size_t i = 0; i < 10; ++i) {
        f.game.loaded_ack[i] = c.game_loaded[i];
        f.game.roster_ack[i] = c.game_ack[i];
        roster.starts[i] = c.game_slots[i];
    }
    f.seat(
        0,
        c.game_occupied0,
        c.game_id0,
        c.game_mark0,
        c.game_status0,
        c.game_number0,
        c.info_host0,
        c.info_flags0,
        c.info_extra0
    );
    f.seat(
        1,
        c.game_occupied1,
        c.game_id1,
        c.game_mark1,
        c.game_status1,
        c.game_number1,
        c.info_host1,
        c.info_flags1,
        c.info_extra1
    );
    f.seat(
        2,
        c.game_occupied2,
        c.game_id2,
        c.game_mark2,
        c.game_status2,
        c.game_number2,
        c.info_host2,
        c.info_flags2,
        c.info_extra2
    );
    f.seat(
        3,
        c.game_occupied3,
        c.game_id3,
        c.game_mark3,
        c.game_status3,
        c.game_number3,
        c.info_host3,
        c.info_flags3,
        c.info_extra3
    );
    f.seat(
        9,
        c.game_occupied9,
        c.game_id9,
        c.game_mark9,
        c.game_status9,
        c.game_number9,
        c.info_host9,
        c.info_flags9,
        c.info_extra9
    );
    f.seat(
        10,
        c.game_occupied10,
        c.game_id10,
        c.game_mark10,
        c.game_status10,
        c.game_number10,
        c.info_host10,
        c.info_sentinel_flags,
        c.info_extra10
    );
    RecordSession session{f.game};
    session.hooks.context = &f;
    session.queued = true;
    session.hooks.enqueue =
        [](void* context, uint32_t sender, std::span<const uint8_t> bytes) -> uint32_t {
        auto& out = *static_cast<RosterFixture*>(context);
        out.messages.push_back(
            {roster_calls_broadcast, sender, 0, {bytes.begin(), bytes.end()}, out.seed}
        );
        return 1u;
    };
    session.hooks.directed = [](void* context,
                                uint32_t sender,
                                uint32_t target,
                                std::span<const uint8_t> bytes) -> uint32_t {
        auto& out = *static_cast<RosterFixture*>(context);
        out.messages.push_back(
            {roster_calls_directed, sender, target, {bytes.begin(), bytes.end()}, out.seed}
        );
        return 1;
    };

    auto expected_game = f.game;
    auto expected_roster = roster;
    auto expected_seed = f.seed;
    constexpr size_t roster_begin = 12336;
    constexpr size_t seed_begin = 20;
    for (size_t j = 0; j < c.change_count; ++j) {
        const auto& change = roster_changes[c.first_change + j];
        const size_t pos = change.offset;
        if (change.buffer == roster_stream) {
            OA_CHECK(pos >= seed_begin && pos < seed_begin + sizeof expected_seed);
            if (pos >= seed_begin && pos < seed_begin + sizeof expected_seed)
                reinterpret_cast<uint8_t*>(&expected_seed)[pos - seed_begin] = change.value;
        } else if (
            change.buffer == roster_game && pos >= roster_begin &&
            pos < roster_begin + sizeof expected_roster
        ) {
            reinterpret_cast<uint8_t*>(&expected_roster)[pos - roster_begin] = change.value;
        } else {
            OA_CHECK(change.buffer == roster_game && pos < sizeof expected_game);
            if (change.buffer == roster_game && pos < sizeof expected_game)
                reinterpret_cast<uint8_t*>(&expected_game)[pos] = change.value;
        }
    }
    const auto hooks = roster_hooks(f);
    OA_CHECK(net_send_loaded_and_roster(session, roster, f.seed, hooks) == c.result);
    OA_CHECK(std::memcmp(&f.game, &expected_game, sizeof expected_game) == 0);
    OA_CHECK(std::memcmp(&roster, &expected_roster, sizeof expected_roster) == 0);
    OA_CHECK(f.seed == expected_seed);
    uint32_t draw_state = c.stream_state;
    size_t sent = 0;
    for (size_t j = 0; j < c.call_count; ++j) {
        const auto& call = roster_calls[c.first_call + j];
        if (call.called == roster_calls_generator) {
            OA_CHECK(call.argument_count == 0 && call.result.buffer == roster_stream);
            oa::base::rand15::rand15_step(&draw_state);
            continue;
        }
        OA_CHECK(sent < f.messages.size());
        if (sent >= f.messages.size())
            break;
        const auto& message = f.messages[sent++];
        OA_CHECK(message.seed == draw_state);
        OA_CHECK(message.kind == call.called);
        OA_CHECK(message.sender == call.arguments[0].offset);
        const bool directed = call.called == roster_calls_directed;
        if (directed)
            OA_CHECK(message.target == call.arguments[1].offset);
        OA_CHECK(call.argument_count == (directed ? 4 : 3));
        OA_CHECK(call.arguments[directed ? 2 : 1].buffer == -2);
        OA_CHECK(
            message.bytes.size() == static_cast<size_t>(call.arguments[directed ? 3 : 2].offset)
        );
        OA_CHECK(
            std::equal(
                message.bytes.begin(),
                message.bytes.end(),
                expected_packet.begin(),
                expected_packet.end()
            )
        );
    }
    OA_CHECK(sent == f.messages.size());
    OA_CHECK(f.seed == draw_state);
}

/// Compares each send with its complete wire payload, including empty slots.
void check_roster() {
    const std::vector<uint8_t> packets[] = {
        // guest missing load
        {0x14},
        // guest complete without roster
        {0x14},
        // host waits for final mark
        {},
        // host responds while waiting for load
        {},
        // host assigns fixed starts except observers
        {0x1c, 0x20, 0x12, 0x01, 0xa0, 0x00, 0x21, 0x12, 0x01, 0xa0, 0x01, 0x22, 0x12,
         0x01, 0xa0, 0xff, 0x23, 0x12, 0x01, 0xa0, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
         0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
         0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0x29, 0x12, 0x01, 0xa0, 0x02},
        // host resends cached assignment
        {0x1c, 0x20, 0x12, 0x01, 0xa0, 0x09, 0x21, 0x12, 0x01, 0xa0, 0x08, 0x22, 0x12,
         0x01, 0xa0, 0x07, 0x23, 0x12, 0x01, 0xa0, 0x06, 0xff, 0xff, 0xff, 0xff, 0x05,
         0xff, 0xff, 0xff, 0xff, 0x04, 0xff, 0xff, 0xff, 0xff, 0x03, 0xff, 0xff, 0xff,
         0xff, 0x02, 0xff, 0xff, 0xff, 0xff, 0x01, 0x29, 0x12, 0x01, 0xa0, 0x00},
        // host pending last roster response
        {0x1c, 0x20, 0x12, 0x01, 0xa0, 0x00, 0x21, 0x12, 0x01, 0xa0, 0x01, 0x22, 0x12,
         0x01, 0xa0, 0x02, 0x23, 0x12, 0x01, 0xa0, 0x03, 0xff, 0xff, 0xff, 0xff, 0xff,
         0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
         0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0x29, 0x12, 0x01, 0xa0, 0x04},
        // guest missing last acknowledgement
        {0x14},
        // one random start
        {0x14},
        // computer hosts while local sends
        {0x1c, 0x20, 0x12, 0x01, 0xa0, 0x01, 0x21, 0x12, 0x01, 0xa0, 0x02, 0xff, 0xff,
         0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
         0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
         0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0x29, 0x12, 0x01, 0xa0, 0x00},
        // last local speaker with computer in reserve
        {0x14},
        // host complete
        {0x14},
        // host ignores unoccupied remote and unrelated status
        {0x14},
        // two starts below shuffle threshold
        {0x1c, 0x20, 0x12, 0x01, 0xa0, 0x00, 0xff, 0xff, 0xff, 0xff, 0xff, 0x22, 0x12,
         0x01, 0xa0, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
         0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
         0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0x29, 0x12, 0x01, 0xa0, 0x01},
        // two starts at shuffle threshold
        {0x1c, 0x20, 0x12, 0x01, 0xa0, 0x01, 0xff, 0xff, 0xff, 0xff, 0xff, 0x22, 0x12,
         0x01, 0xa0, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
         0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
         0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0x29, 0x12, 0x01, 0xa0, 0x00},
        // shuffle three
        {0x1c, 0x20, 0x12, 0x01, 0xa0, 0x02, 0x21, 0x12, 0x01, 0xa0, 0x00, 0xff, 0xff,
         0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
         0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
         0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0x29, 0x12, 0x01, 0xa0, 0x01},
        // shuffle five
        {0x1c, 0x20, 0x12, 0x01, 0xa0, 0x02, 0x21, 0x12, 0x01, 0xa0, 0x04, 0x22, 0x12,
         0x01, 0xa0, 0x03, 0x23, 0x12, 0x01, 0xa0, 0x01, 0xff, 0xff, 0xff, 0xff, 0xff,
         0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
         0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0x29, 0x12, 0x01, 0xa0, 0x00},
        // shuffle excludes observers
        {0x1c, 0x20, 0x12, 0x01, 0xa0, 0x01, 0x21, 0x12, 0x01, 0xa0, 0xff, 0x22, 0x12,
         0x01, 0xa0, 0x02, 0x23, 0x12, 0x01, 0xa0, 0x00, 0xff, 0xff, 0xff, 0xff, 0xff,
         0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
         0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0x29, 0x12, 0x01, 0xa0, 0xff},
        // high host bit
        {0x1c, 0x20, 0x12, 0x01, 0xa0, 0x00, 0x21, 0x12, 0x01, 0xa0, 0x01, 0x22, 0x12,
         0x01, 0xa0, 0xff, 0x23, 0x12, 0x01, 0xa0, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
         0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
         0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0x29, 0x12, 0x01, 0xa0, 0x02},
        // no host and empty sentinel
        {0x14},
        // no host and local sentinel
        {0x1c, 0x20, 0x12, 0x01, 0xa0, 0x00, 0x21, 0x12, 0x01, 0xa0, 0x01, 0x22, 0x12,
         0x01, 0xa0, 0xff, 0x23, 0x12, 0x01, 0xa0, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
         0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
         0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0x29, 0x12, 0x01, 0xa0, 0x02},
        // empty first slot with host byte
        {0x1c, 0xff, 0xff, 0xff, 0xff, 0xff, 0x21, 0x12, 0x01, 0xa0, 0x00, 0x22, 0x12,
         0x01, 0xa0, 0xff, 0x23, 0x12, 0x01, 0xa0, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
         0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
         0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0x29, 0x12, 0x01, 0xa0, 0x01},
        // unoccupied marked seat before local computer
        {0x14},
        // host without human seat
        {0x1c, 0x20, 0x12, 0x01, 0xa0, 0x00, 0x21, 0x12, 0x01, 0xa0, 0x01, 0x22, 0x12,
         0x01, 0xa0, 0xff, 0x23, 0x12, 0x01, 0xa0, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
         0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
         0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0x29, 0x12, 0x01, 0xa0, 0x02},
        // free slot with stale id and host mark
        {0x1c, 0xff, 0xff, 0xff, 0xff, 0xff, 0x21, 0x12, 0x01, 0xa0, 0x00, 0x22, 0x12,
         0x01, 0xa0, 0xff, 0x23, 0x12, 0x01, 0xa0, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
         0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
         0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0x29, 0x12, 0x01, 0xa0, 0x01},
    };
    static_assert(std::size(packets) == oa::test::row_count<decltype(roster_cases)>);
    for (size_t i = 0; i < std::size(packets); ++i)
        check_roster_case(roster_cases[i], packets[i]);
}

enum FlyReadBuffer : int8_t {
    fly_read_nav,
    fly_read_unit,
    fly_read_motion,
    fly_read_stream,
    fly_read_words,
    fly_read_old,
    fly_read_goal,
    fly_read_slots
};

struct FlyReadCase {
    const char* name{};
    oa::test::Ref flyer{};
    oa::test::Ref bits{};
    oa::test::Ref nav_goal{};
    oa::test::Ref nav_unit{};
    oa::test::Ref unit_motion{};
    uint8_t unit_activity{};
    uint16_t motion_flags{};
    oa::test::Ref stream_base{};
    uint32_t stream_bit{};
    uint32_t words_data[8]{};
    uint32_t slots_old{};
    uint32_t slots_unit{};
    uint32_t slots_goal{};
    /// Index into fly_read_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into fly_read_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum FlyReadCalled : uint8_t {
    fly_read_calls_drop,
    fly_read_calls_reserve,
    fly_read_calls_activity
};

using FlyReadCall = oa::test::Call<FlyReadCalled, 3>;

inline const auto& fly_read_cases = reference_file.cases<FlyReadCase, 7>("fly_read");
inline const auto& fly_read_changes = reference_file.changes<38>("fly_read");
inline const auto& fly_read_calls = reference_file.calls<FlyReadCalled, 3, 14>("fly_read");

enum FlyWriteBuffer : int8_t {
    fly_write_nav,
    fly_write_unit,
    fly_write_motion,
    fly_write_stream,
    fly_write_words,
    fly_write_goal
};

struct FlyWriteCase {
    const char* name{};
    oa::test::Ref flyer{};
    oa::test::Ref bits{};
    oa::test::Ref nav_goal{};
    oa::test::Ref nav_unit{};
    uint8_t nav_flag{};
    oa::test::Ref unit_motion{};
    uint16_t motion_flags{};
    uint32_t stream_bit{};
    uint32_t stream_capacity{};
    oa::test::Ref stream_base{};
    uint32_t words_data[8]{};
    uint16_t goal_flags{};
    int32_t goal_x{};
    uint16_t goal_heading{};
    /// Index into fly_write_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into fly_write_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum FlyWriteCalled : uint8_t { fly_write_calls_kind, fly_write_calls_sliding };

using FlyWriteCall = oa::test::Call<FlyWriteCalled, 1>;

inline const auto& fly_write_cases = reference_file.cases<FlyWriteCase, 5>("fly_write");
inline const auto& fly_write_changes = reference_file.changes<27>("fly_write");
inline const auto& fly_write_calls = reference_file.calls<FlyWriteCalled, 1, 7>("fly_write");

namespace flyer_cases {

using sim::map::FlyingGoal;
using sim::movement::LocalFlyer;
using sim::movement::RemoteFlyer;
using sim::movement::Motion;

/// Applies recorded changes to a copy, keeping all the other bytes for comparison.
template <class T>
void change(T& copy, uint32_t offset, uint8_t byte) {
    OA_CHECK(offset < sizeof copy);
    if (offset < sizeof copy)
        reinterpret_cast<unsigned char*>(&copy)[offset] = byte;
}

/// Supplies the goal kind in the sequence requested by the navigator.
struct Queries {
    std::span<const FlyWriteCall> remaining{};
    oa_ref32 goal{};
};

void check_write(const FlyWriteCase& row) {
    Motion motion{};
    motion.flags = row.motion_flags;
    LocalFlyer flyer{};
    flyer.prefix.goal = row.nav_goal.buffer == fly_write_goal ? 9u : 0u;
    flyer.flag = row.nav_flag;
    FlyingGoal target{};
    target.flags = row.goal_flags;
    target.arrival_radius = static_cast<int16_t>(row.goal_x);
    FlyingGoal::Seek slide{};
    slide.flags = row.goal_flags;
    slide.point.x = row.goal_x;
    slide.heading = row.goal_heading;
    Queries queries{{fly_write_calls + row.first_call, row.call_count}, flyer.prefix.goal};
    FlyerGoalHooks hooks{};
    hooks.context = &queries;
    hooks.kind = [](void* context, oa_ref32 ref) -> uint32_t {
        auto& q = *static_cast<Queries*>(context);
        OA_CHECK(!q.remaining.empty());
        if (q.remaining.empty())
            return 0;
        const auto call = q.remaining.front();
        q.remaining = q.remaining.subspan(1);
        OA_CHECK(ref == q.goal && call.arguments[0].buffer == fly_write_goal);
        return static_cast<uint32_t>(call.result.offset);
    };
    auto expected = flyer;
    uint32_t cursor[] = {0, row.stream_bit};
    std::array<uint8_t, 32> bytes{};
    for (unsigned i = 0; i < 8; ++i)
        oa::netgame::store_u32(bytes.data() + 4 * i, row.words_data[i]);
    auto payload = bytes;
    for (const auto& c : std::span{fly_write_changes}.subspan(row.first_change, row.change_count)) {
        if (c.buffer == fly_write_nav)
            change(expected, c.offset, c.value);
        else if (c.buffer == fly_write_stream)
            change(cursor, c.offset, c.value);
        else if (c.buffer == fly_write_words)
            change(payload, c.offset, c.value);
        else
            OA_CHECK(false);
    }
    oa::netgame::BitWriter writer{};
    oa::netgame::bit_writer_attach(&writer, bytes.data(), row.stream_capacity, 0, row.stream_bit);
    net_write_unit_child_bits(
        flyer, motion, {flyer.prefix.goal, &target, &slide}, nullptr, writer, hooks
    );
    OA_CHECK(queries.remaining.empty());
    OA_CHECK(writer.error == oa::netgame::WireError::ok);
    OA_CHECK(writer.word_index == cursor[0] && writer.bit_position == cursor[1]);
    OA_CHECK(bytes == payload);
    if (row.goal_heading == 0x1234)
        OA_CHECK(writer.word_index == 6 && writer.bit_position == 23);
    OA_CHECK(std::memcmp(&expected, &flyer, sizeof flyer) == 0);
}

/// Matches the release, the offered slot and the activity change in order.
struct Events {
    std::span<const FlyReadCall> remaining{};
    const FlyReadCase& row;
    KingdomsUnit& unit;
    RemoteFlyer& flyer;

    /// A supplied slide slot is filled before the motion change. A failed request leaves it empty.
    void check_reservation() {
        if (remaining.empty() || remaining.front().called != fly_read_calls_reserve)
            return;
        const auto call = take(fly_read_calls_reserve);
        if (call.result.buffer == fly_read_goal) {
            OA_CHECK(call.arguments[0].offset == 44);
            OA_CHECK(flyer.prefix.goal == row.slots_goal);
        } else {
            OA_CHECK(call.result.buffer == -1 && flyer.prefix.goal == 0);
        }
    }

    FlyReadCall take(FlyReadCalled kind) {
        OA_CHECK(!remaining.empty());
        if (remaining.empty())
            return {};
        auto call = remaining.front();
        remaining = remaining.subspan(1);
        OA_CHECK(call.called == kind);
        return call;
    }
};

void check_read(const FlyReadCase& row) {
    RemoteFlyer flyer{};
    flyer.prefix.goal = row.nav_goal.buffer == fly_read_old ? row.slots_old : 0;
    flyer.prefix.unit = row.slots_unit;
    KingdomsUnit unit{};
    unit.activity = row.unit_activity;
    const auto before = unit;
    Motion motion{};
    motion.flags = row.motion_flags;
    auto expected = flyer;
    auto expected_motion = motion;
    uint32_t cursor[] = {0, 0, row.stream_bit};
    std::array<uint8_t, 54> expected_goal{};
    for (const auto& c : std::span{fly_read_changes}.subspan(row.first_change, row.change_count)) {
        if (c.buffer == fly_read_nav)
            change(expected, c.offset, c.value);
        else if (c.buffer == fly_read_stream)
            change(cursor, c.offset, c.value);
        else if (c.buffer == fly_read_motion)
            change(expected_motion, c.offset, c.value);
        else if (c.buffer == fly_read_goal)
            change(expected_goal, c.offset, c.value);
        else
            OA_CHECK(false);
    }

    std::span<const FlyReadCall> calls{fly_read_calls + row.first_call, row.call_count};
    Events events{calls, row, unit, flyer};
    FlyerGoalHooks hooks{};
    hooks.context = &events;
    hooks.drop = [](void* context, oa_ref32 goal, uint8_t release) {
        auto& e = *static_cast<Events*>(context);
        const auto call = e.take(fly_read_calls_drop);
        OA_CHECK(call.arguments[0].buffer == fly_read_old && goal == e.row.slots_old);
        OA_CHECK(goal == e.flyer.prefix.goal && release == call.arguments[1].offset);
    };
    sim::movement::GoalHooks targets{};
    targets.context = &events;
    targets.link_make =
        [](void* context, sim::movement::AirborneLink* link, KingdomsUnit* bound, uint32_t extra) {
            auto& e = *static_cast<Events*>(context);
            const auto call = e.take(fly_read_calls_reserve);
            OA_CHECK(call.arguments[0].offset == 54 && call.result.buffer == fly_read_goal);
            OA_CHECK(e.flyer.prefix.goal == 0 && bound == nullptr && extra == 0);
            *link = {};
        };
    sim::movement::ClassMotionHooks activity{};
    activity.context = &events;
    activity.send_activity = [](void* context, KingdomsUnit& actor, int32_t kind, int32_t active) {
        auto& e = *static_cast<Events*>(context);
        e.check_reservation();
        const auto call = e.take(fly_read_calls_activity);
        OA_CHECK(call.arguments[0].buffer == fly_read_unit && &actor == &e.unit);
        OA_CHECK(call.arguments[1].offset == kind && call.arguments[2].offset == active);
        OA_CHECK((actor.activity & kind) == active);
    };
    FlyingGoal target{};
    FlyingGoal::Seek slide{};
    FlyerGoalSlot offer{row.slots_goal, &target, &slide};
    bool slides = false;
    for (const auto& call : calls) {
        if (call.called == fly_read_calls_reserve) {
            slides = call.arguments[0].offset == 44;
            if (call.result.buffer == -1)
                offer = {};
        }
    }
    if (slides && offer.sliding)
        slide.owner = {1, 17};
    std::array<uint8_t, 32> bytes{};
    for (unsigned i = 0; i < 8; ++i)
        oa::netgame::store_u32(bytes.data() + 4 * i, row.words_data[i]);
    oa::netgame::BitReader stream{};
    oa::netgame::bit_reader_init(&stream, bytes.data(), bytes.size());
    stream.bit_position = row.stream_bit;
    const KingdomsGame game{};
    OA_CHECK(net_read_unit_child_bits(
        flyer, unit, motion, game, {}, {}, offer, stream, hooks, targets, activity
    ));
    events.check_reservation();
    OA_CHECK(events.remaining.empty());
    OA_CHECK(stream.word_index == cursor[1] && stream.bit_position == cursor[2]);
    OA_CHECK(std::memcmp(&expected, &flyer, sizeof flyer) == 0);
    OA_CHECK(std::memcmp(&motion, &expected_motion, sizeof motion) == 0);
    OA_CHECK(std::memcmp(&before, &unit, sizeof unit) == 0);
    if (slides) {
        if (offer.sliding) {
            // A seek goal has kind three and belongs to the flyer, independent of any order.
            OA_CHECK(slide.owner.kind == 3 && slide.owner.order == 0);
            OA_CHECK(slide.unit == row.slots_unit);
            FlyingGoal::Seek expected_slide{};
            std::memcpy(&expected_slide, expected_goal.data(), sizeof expected_slide);
            expected_slide.owner.kind = 3;
            OA_CHECK(std::memcmp(&slide, &expected_slide, sizeof slide) == 0);
            if (slide.flags & 1) {
                OA_CHECK(slide.heading == 0x1234);
                OA_CHECK((motion.flags & 3) == 2);
                OA_CHECK(stream.word_index == 6 && stream.bit_position == 21);
            }
        } else {
            OA_CHECK(std::memcmp(&slide, expected_goal.data(), sizeof slide) == 0);
        }
    } else
        OA_CHECK(std::memcmp(&target, expected_goal.data(), sizeof target) == 0);
}

} // namespace flyer_cases

void check_children() {
    for (const auto& row : fly_write_cases)
        flyer_cases::check_write(row);
    for (const auto& row : fly_read_cases)
        flyer_cases::check_read(row);

    sim::movement::RemoteFlyer flyer{};
    KingdomsUnit unit{};
    sim::movement::Motion motion{};
    const KingdomsGame game{};
    oa::netgame::BitReader empty{};
    OA_CHECK(!net_read_unit_child_bits(flyer, unit, motion, game, {}, {}, {}, empty, {}, {}, {}));
    const uint8_t prefix[] = {0};
    oa::netgame::BitReader short_mode{prefix, 1, 0, 6};
    OA_CHECK(
        !net_read_unit_child_bits(flyer, unit, motion, game, {}, {}, {}, short_mode, {}, {}, {})
    );
}

enum ConvertBuffer : int8_t {
    convert_old,
    convert_owner,
    convert_target,
    convert_placed,
    convert_def,
    convert_msg,
    convert_game,
    convert_end
};

struct ConvertCase {
    const char* name{};
    oa::test::Ref source{};
    oa::test::Ref destination{};
    oa::test::Ref incoming{};
    uint16_t old_type{};
    uint16_t old_slot{};
    int32_t old_x{};
    int32_t old_y{};
    int32_t old_z{};
    uint16_t old_bank{};
    uint16_t old_heading{};
    uint16_t old_pitch{};
    oa::test::Ref old_owner{};
    uint32_t old_delay{};
    /// Bit pattern.
    uint32_t old_build{};
    int16_t old_health{};
    uint8_t old_activity{};
    int32_t old_speed{};
    uint32_t old_flags{};
    uint32_t owner_occupied{};
    uint32_t owner_id{};
    uint8_t owner_status{};
    uint32_t target_occupied{};
    uint32_t target_id{};
    uint8_t target_status{};
    uint8_t target_index{};
    uint16_t placed_slot{};
    oa::test::Ref placed_definition{};
    uint32_t placed_flags{};
    uint32_t def_traits{};
    int32_t msg_build{};
    int32_t msg_health{};
    uint16_t msg_bank{};
    uint16_t msg_heading{};
    uint16_t msg_pitch{};
    oa::test::Ref game_mission{};
    oa::test::Ref world{};
    uint16_t result{};
    /// Index into convert_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into convert_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ConvertCalled : uint8_t {
    convert_calls_notify,
    convert_calls_target_id,
    convert_calls_broadcast,
    convert_calls_hit,
    convert_calls_place,
    convert_calls_activity
};

using ConvertCall = oa::test::Call<ConvertCalled, 10>;

inline const auto& convert_cases = reference_file.cases<ConvertCase, 15>("convert");
inline const auto& convert_changes = reference_file.changes<53>("convert");
inline const auto& convert_calls = reference_file.calls<ConvertCalled, 10, 28>("convert");

/// Checks calls as they occur, including the order of the broadcast and the removal hit.
struct ConversionRun {
    const ConvertCase& row;
    KingdomsUnit old{};
    KingdomsUnit placed{};
    sim::core::units::UnitEnv units{};
    sim::combat::Announcements combat{units};
    sim::orders::IssueOrderHooks activity{};
    std::vector<uint8_t> bytes{};
    uint32_t sender{};
    uint32_t count{};

    /// Returns the next expected call, keeping a failed count inside the case table.
    const ConvertCall& next(ConvertCalled kind) {
        OA_CHECK(count < row.call_count);
        if (count >= row.call_count)
            return convert_calls[0];
        const auto& call = convert_calls[row.first_call + count++];
        OA_CHECK(call.called == kind);
        return call;
    }
};

ConversionRun* converting{};

} // namespace

namespace oa::kingdoms::sim::core::units {

/// Supplies a prepared slot or refuses the placement, checking all ten arguments.
KingdomsUnit* place_for_conversion(
    UnitEnv& env,
    uint32_t seat,
    uint32_t type,
    int32_t x,
    int32_t y,
    int32_t z,
    int32_t selector,
    uint32_t flags,
    uint32_t slot,
    int32_t gate,
    int32_t pool
) {
    auto& run = *converting;
    const auto& call = run.next(convert_calls_place);
    const auto& args = call.arguments;
    OA_CHECK(&env == &run.units);
    OA_CHECK(seat == static_cast<uint8_t>(args[0].offset));
    // Only the low word is the type. Its argument shares the stack's upper word.
    OA_CHECK(type == run.row.old_type);
    OA_CHECK(static_cast<uint32_t>(x) == args[2].offset);
    OA_CHECK(static_cast<uint32_t>(y) == args[3].offset);
    OA_CHECK(static_cast<uint32_t>(z) == args[4].offset);
    OA_CHECK(selector == args[5].offset);
    OA_CHECK(flags == args[6].offset);
    OA_CHECK(slot == args[7].offset);
    OA_CHECK(gate == args[8].offset);
    OA_CHECK(pool == args[9].offset);
    return call.result.buffer == convert_placed ? &run.placed : nullptr;
}

} // namespace oa::kingdoms::sim::core::units

namespace oa::kingdoms::sim::combat {

/// Checks the outgoing bytes before accepting the hit on the old slot.
void remove_for_conversion(
    Announcements& combat,
    const KingdomsUnit* attacker,
    KingdomsUnit& victim,
    int32_t amount,
    uint32_t kind,
    uint32_t heading
) {
    auto& run = *converting;
    if (!run.bytes.empty()) {
        const auto& target = run.next(convert_calls_target_id);
        OA_CHECK(target.arguments[0].buffer == convert_target);
        OA_CHECK(target.result.offset == run.row.target_id);
        const auto& broadcast = run.next(convert_calls_broadcast);
        OA_CHECK(run.sender == broadcast.arguments[0].offset);
        OA_CHECK(run.bytes.size() == static_cast<size_t>(broadcast.arguments[2].offset));
        constexpr uint8_t human[] = {19,  33,  227, 13,  38, 0,  0,   203, 255, 255, 255,
                                     221, 254, 255, 255, 99, 82, 173, 152, 160, 243};
        constexpr uint8_t computer[] = {19, 33, 227, 13, 38, 0,  0,   0,   2,   0,  0,
                                        65, 1,  0,   0,  99, 82, 173, 152, 160, 243};
        const auto& expected = run.row.owner_status == 1 ? human : computer;
        OA_CHECK(std::ranges::equal(run.bytes, expected));
        run.bytes.clear();
    }
    const auto& call = run.next(convert_calls_hit);
    OA_CHECK(&combat == &run.combat);
    OA_CHECK(attacker == nullptr && call.arguments[0].offset == 0);
    OA_CHECK(&victim == &run.old && call.arguments[1].buffer == convert_old);
    OA_CHECK(amount == call.arguments[2].offset);
    OA_CHECK(kind == call.arguments[3].offset);
    OA_CHECK(heading == call.arguments[4].offset);
}

} // namespace oa::kingdoms::sim::combat

namespace oa::kingdoms::sim::orders {

/// Applies the activity byte without starting scripts or sending notices.
void activity_for_conversion(
    KingdomsUnit& unit, uint32_t mask, uint32_t value, const IssueOrderHooks& hooks
) {
    auto& run = *converting;
    const auto& call = run.next(convert_calls_activity);
    OA_CHECK(&hooks == &run.activity);
    OA_CHECK(&unit == &run.placed && call.arguments[0].buffer == convert_placed);
    OA_CHECK(mask == static_cast<uint8_t>(call.arguments[1].offset));
    OA_CHECK(value == call.arguments[2].offset);
    unit.activity = static_cast<uint8_t>(value != 0 ? unit.activity | mask : unit.activity & ~mask);
}

} // namespace oa::kingdoms::sim::orders

namespace {

/// Exercises both owner routes, replacement failure and the conditions that block a transfer.
void check_convert() {
    for (const auto& row : convert_cases) {
        ConversionRun run{row};
        converting = &run;
        KingdomsGame game{};
        RecordSession session{game};
        PacketCapture capture{run.bytes, run.sender};
        capture.bind(session);
        game.mission_end = 17;
        const unsigned owner_index = row.destination.buffer == convert_owner ? 10 : 0;
        auto& owner = game.players[owner_index];
        owner.occupied = row.owner_occupied;
        owner.directplay_id = row.owner_id;
        owner.status = row.owner_status;
        auto& target = game.players[row.target_index];
        target.occupied = row.target_occupied;
        target.directplay_id = row.target_id;
        target.index = row.target_index;
        target.status = row.target_status;
        KingdomsUnitDef definitions[2]{};
        definitions[1].trait_flags = row.def_traits;
        run.units.defs = definitions;
        run.units.def_count = 2;
        run.units.game = &game;
        run.units.activity = &run.activity;
        auto& old = run.old;
        old.type_index = row.old_type;
        old.slot_index = row.old_slot;
        old.pos_x = row.old_x;
        old.pos_y = row.old_y;
        old.pos_z = row.old_z;
        old.bank = row.old_bank;
        old.heading = row.old_heading;
        old.pitch = row.old_pitch;
        old.seat = row.old_owner.buffer == convert_owner ? owner_index + 1 : 0;
        old.occupy_follow = row.old_delay;
        old.build_remaining = std::bit_cast<float>(row.old_build);
        old.health = row.old_health;
        old.activity = row.old_activity;
        old.speed_limit = row.old_speed;
        old.flags = row.old_flags;
        run.placed.slot_index = row.placed_slot;
        run.placed.def = 1;
        run.placed.flags = row.placed_flags;
        wire::ConvertMessage message{};
        oa::base::bytes::store_le32(message.build, static_cast<uint32_t>(row.msg_build));
        oa::base::bytes::store_le32(message.health, static_cast<uint32_t>(row.msg_health));
        oa::base::bytes::store_le16(message.bank, row.msg_bank);
        oa::base::bytes::store_le16(message.heading, row.msg_heading);
        oa::base::bytes::store_le16(message.pitch, row.msg_pitch);

        ConvertHooks hooks{};
        hooks.context = &run;
        hooks.place = sim::core::units::place_for_conversion;
        hooks.hit = sim::combat::remove_for_conversion;
        hooks.activity = sim::orders::activity_for_conversion;
        hooks.mission_convert = [](void* context, oa_ref32 mission, KingdomsUnit& unit) {
            auto& state = *static_cast<ConversionRun*>(context);
            const auto& call = state.next(convert_calls_notify);
            OA_CHECK(mission == 17 && call.arguments[0].buffer == convert_end);
            OA_CHECK(&unit == &state.old && call.arguments[1].buffer == convert_old);
        };
        auto expected_old = std::bit_cast<std::array<uint8_t, sizeof(KingdomsUnit)>>(old);
        auto expected_placed = std::bit_cast<std::array<uint8_t, sizeof(KingdomsUnit)>>(run.placed);
        for (uint32_t i = 0; i < row.change_count; ++i) {
            const auto& change = convert_changes[row.first_change + i];
            OA_CHECK(change.buffer == convert_old || change.buffer == convert_placed);
            auto& bytes = change.buffer == convert_old ? expected_old : expected_placed;
            bytes.at(change.offset) = change.value;
        }
        const auto& destination = row.destination.buffer == convert_owner ? owner : target;
        const auto* incoming = row.incoming.buffer == convert_msg ? &message : nullptr;
        // Placement succeeded but the supplied definition window ends just before this slot.
        if (std::ranges::any_of(
                std::span{convert_calls}.subspan(row.first_call, row.call_count),
                [](const ConvertCall& call) {
                    return call.called == convert_calls_place &&
                           call.result.buffer == convert_placed;
                }
            )) {
            oa::test::expect_not_implemented("unit definition", [&] {
                run.units.def_count = 1;
                (void)net_send_unit_convert(session, run.combat, hooks, old, destination, incoming);
            });
            oa::test::expect_not_implemented("net_send_unit_activity", [&] {
                hooks.activity = nullptr;
                (void)net_send_unit_convert(session, run.combat, hooks, old, destination, incoming);
            });
            oa::test::expect_not_implemented("net_send_unit_activity", [&] {
                run.units.activity = nullptr;
                (void)net_send_unit_convert(session, run.combat, hooks, old, destination, incoming);
            });
        }
        OA_CHECK(
            net_send_unit_convert(session, run.combat, hooks, old, destination, incoming) ==
            row.result
        );
        OA_CHECK(run.count == row.call_count);
        OA_CHECK(run.bytes.empty());
        OA_CHECK(std::memcmp(&old, expected_old.data(), sizeof old) == 0);
        OA_CHECK(std::memcmp(&run.placed, expected_placed.data(), sizeof run.placed) == 0);
        converting = nullptr;
    }
}

/// Invalid storage windows, missing operations and an empty datagram at the engine boundary.
void check_delivery_contracts() {
    KingdomsGame game{};
    RecordSession session{game};
    game.send_enable = 1;
    game.players[0].occupied = 1;
    game.players[0].directplay_id = 133;
    game.players[0].status = 1;
    session.hooks.send =
        [](oa::netgame::session::Session*, uint32_t, uint32_t, const uint8_t*, uint32_t) noexcept {
            OA_CHECK(false);
            return 1u;
        };
    OA_CHECK(net_broadcast_record(session, 133, {}) == 0);
    KingdomsUnit unit{};
    GivenName names[2]{};
    unit.slot_index = 1;
    oa::test::expect_not_implemented("unit seat", [&] {
        net_send_unit_name(session, unit, names, "Elm", 1);
    });
    unit.seat = 1;
    unit.slot_index = 2;
    oa::test::expect_not_implemented("given name slot", [&] {
        net_send_unit_name(session, unit, std::span{names}.first(1), "Elm", 0);
    });
    unit.slot_index = 1;
    unit.heap_block = 2;
    oa::test::expect_not_implemented("given name slot", [&] {
        net_send_unit_name(session, unit, std::span{names}.first(1), "Elm", 0);
    });
    oa::test::expect_not_implemented("sliding goal", [] {
        sim::movement::LocalFlyer flyer{};
        flyer.prefix.goal = 1;
        sim::movement::Motion motion{};
        FlyerGoalHooks hooks{};
        hooks.kind = [](void*, oa_ref32) -> uint32_t { return 3; };
        oa::netgame::BitWriter writer{};
        std::array<uint8_t, 32> bytes{};
        oa::netgame::bit_writer_attach(&writer, bytes.data(), 8, 0, 0);
        net_write_unit_child_bits(flyer, motion, {1, nullptr, nullptr}, nullptr, writer, hooks);
    });
}
} // namespace

int main() {
    check_delivery_contracts();
    check_modes();
    check_broadcast();
    check_ring();
    check_layout();
    check_load();
    check_position();
    check_names();
    check_roster();
    check_children();
    check_convert();
    return oa::test::check_exit_status();
}
