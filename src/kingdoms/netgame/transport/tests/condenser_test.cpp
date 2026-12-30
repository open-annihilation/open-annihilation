// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/netgame/transport/condenser.hpp"
#include "oa/base/rand15.hpp"
#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>

namespace {
namespace net = oa::netgame;
using oa::kingdoms::oa_ref32;
using namespace oa::kingdoms::netgame::transport;

// clang-format off
inline constexpr oa::test::ReferenceCases reference_file{"src/kingdoms/netgame/transport/tests/cases/condenser_test.txt"};

struct JoinSizeCase {
    uint8_t result{};
};

inline const auto& join_size_cases = reference_file.cases<JoinSizeCase, 1>("join_size");

enum StageBuffer : int8_t { stage_state, stage_payload, stage_body, stage_larger };

struct StageCase {
    oa::test::Ref self{};
    oa::test::Ref source{};
    uint32_t length{};
    oa::test::Ref state_body{};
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

enum StageCalled : uint8_t { stage_calls_release, stage_calls_allocate, stage_calls_message };

inline const auto& stage_cases = reference_file.cases<StageCase, 7>("stage");
inline const auto& stage_changes = reference_file.changes<57>("stage");
inline const auto& stage_calls = reference_file.calls<StageCalled, 4, 3>("stage");

enum SealBuffer : int8_t { seal_state, seal_session, seal_payload, seal_frame, seal_game, seal_options, seal_loss, seal_input };

struct SealCase {
    oa::test::Ref self{};
    oa::test::Ref connection{};
    uint32_t sender{};
    oa::test::Ref state_staged{};
    oa::test::Ref state_wire{};
    uint8_t state_pending{};
    uint32_t state_length{};
    uint32_t state_target{};
    uint32_t game_stored{};
    oa::test::Ref options_loss{};
    uint8_t loss_enabled{};
    uint32_t loss_percent{};
    uint32_t input_seed{};
    oa::test::Ref match{};
    oa::test::Ref settings{};
    uint32_t guaranteed{};
    uint32_t result{};
    /// Index into seal_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into seal_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SealCalled : uint8_t { seal_calls_compress, seal_calls_roll, seal_calls_send, seal_calls_datagram };
using SealCall = oa::test::Call<SealCalled, 5>;

inline const auto& seal_cases = reference_file.cases<SealCase, 7>("seal");
inline const auto& seal_changes = reference_file.changes<76>("seal");
inline const auto& seal_calls = reference_file.calls<SealCalled, 5, 16>("seal");

enum UnpackBuffer : int8_t { unpack_state, unpack_session, unpack_decoded, unpack_packet, unpack_size, unpack_input };

struct UnpackCase {
    oa::test::Ref self{};
    oa::test::Ref connection{};
    oa::test::Ref out{};
    oa::test::Ref length{};
    oa::test::Ref state_decoded{};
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

enum UnpackCalled : uint8_t { unpack_calls_receive, unpack_calls_datagram, unpack_calls_message, unpack_calls_expand };

inline const auto& unpack_cases = reference_file.cases<UnpackCase, 13>("unpack");
inline const auto& unpack_changes = reference_file.changes<73>("unpack");
inline const auto& unpack_calls = reference_file.calls<UnpackCalled, 4, 25>("unpack");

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

} // namespace

int main() {
    for (const auto& sample : join_size_cases)
        OA_CHECK(net_player_data_size() == sample.result);
    check_staging();
    check_send();
    check_receive();
    return oa::test::check_exit_status();
}
