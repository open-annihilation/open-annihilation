// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Frame sends, sender selection and delivery from the Kingdoms record ring.

#include "oa/kingdoms/netgame/transport/receive.hpp"

#include "oa/base/rand15.hpp"
#include "oa/kingdoms/core/net.h"
#include "oa/netgame/transport/session.hpp"
#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"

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

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/netgame/transport/tests/cases/receive_test.txt"
};

struct JoinWordCase {
    uint32_t base{};
    uint32_t result{};
};

inline const auto& join_word_cases = reference_file.cases<JoinWordCase, 3>("join_word");

enum SendBodyBuffer : int8_t {
    send_body_game,
    send_body_payload,
    send_body_body,
    send_body_frame,
    send_body_options,
    send_body_loss
};

struct SendBodyCase {
    uint32_t sender{};
    uint32_t target{};
    oa::test::Ref p_payload{};
    uint32_t length{};
    uint32_t game_stored{};
    oa::test::Ref options_loss{};
    uint8_t loss_enabled{};
    uint32_t loss_percent{};
    oa::test::Ref match{};
    oa::test::Ref settings{};
    uint32_t guaranteed{};
    uint32_t remembered{};
    oa::test::Ref staged{};
    oa::test::Ref wire{};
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

enum SendBodyCalled : uint8_t {
    send_body_calls_compress,
    send_body_calls_send,
    send_body_calls_count,
    send_body_calls_roll
};

using SendBodyCall = oa::test::Call<SendBodyCalled, 5>;

inline const auto& send_body_cases = reference_file.cases<SendBodyCase, 7>("send_body");
inline const auto& send_body_changes = reference_file.changes<121>("send_body");
inline const auto& send_body_calls = reference_file.calls<SendBodyCalled, 5, 15>("send_body");

enum FindPeerBuffer : int8_t { find_peer_receiver, find_peer_game };

struct FindPeerCase {
    oa::test::Ref p_receiver{};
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
    oa::test::Ref match{};
    oa::test::Ref result{};
    /// Index into find_peer_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum FindPeerCalled : uint8_t { find_peer_calls_bind };

inline const auto& find_peer_cases = reference_file.cases<FindPeerCase, 5>("find_peer");
inline const auto& find_peer_calls = reference_file.calls<FindPeerCalled, 2, 3>("find_peer");

enum SplitFrameBuffer : int8_t {
    split_frame_queue,
    split_frame_frame,
    split_frame_copy,
    split_frame_ring
};

struct SplitFrameCase {
    oa::test::Ref p_queue{};
    oa::test::Ref p_frame{};
    uint32_t length{};
    int32_t tick{};
    uint32_t source{};
    uint32_t destination{};
    uint32_t fresh{};
    int32_t queue_previous{};
    uint32_t queue_capacity{};
    uint32_t queue_retries{};
    oa::test::Ref queue_copy{};
    oa::test::Ref queue_ring{};
    uint32_t queue_sender{};
    uint32_t queue_target{};
    uint8_t frame_data[20]{};
    uint32_t ring_used{};
    uint32_t ring_read{};
    int32_t ring_write{};
    uint32_t ring_last_tick{};
    oa::test::Ref ring_last_data{};
    uint32_t ring_last_length{};
    uint32_t short_record{};
    uint32_t first_record{};
    uint32_t small_record{};
    uint32_t result{};
    /// Index into split_frame_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& split_frame_cases = reference_file.cases<SplitFrameCase, 7>("split_frame");
inline const auto& split_frame_changes = reference_file.changes<154>("split_frame");

enum DueRecordBuffer : int8_t {
    due_record_receiver,
    due_record_session,
    due_record_packet,
    due_record_size,
    due_record_ring,
    due_record_body,
    due_record_game
};

struct DueRecordCase {
    oa::test::Ref p_receiver{};
    oa::test::Ref p_session{};
    oa::test::Ref p_packet{};
    oa::test::Ref p_size{};
    int32_t receiver_first{};
    oa::test::Ref receiver_ring{};
    uint32_t receiver_from{};
    uint32_t receiver_to{};
    int32_t receiver_next{};
    oa::test::Ref receiver_buffer{};
    uint32_t receiver_capacity{};
    uint32_t size_capacity{};
    uint32_t ring_count{};
    uint32_t ring_read{};
    uint32_t ring_write{};
    int32_t ring_stamp{};
    oa::test::Ref ring_data{};
    uint32_t ring_length{};
    uint8_t body_data[8]{};
    oa::test::Ref match{};
    uint32_t result{};
    /// Index into due_record_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into due_record_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum DueRecordCalled : uint8_t { due_record_calls_clock, due_record_calls_decode };

inline const auto& due_record_cases = reference_file.cases<DueRecordCase, 6>("due_record");
inline const auto& due_record_changes = reference_file.changes<27>("due_record");
inline const auto& due_record_calls = reference_file.calls<DueRecordCalled, 4, 9>("due_record");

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
    return oa::test::check_exit_status();
}
