// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The shown traffic rates, and the buffers of the shared packet condenser.

#include "oa/base/layout.h"
#include "oa/netgame/transport/condenser.hpp"

#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"
#include "oa/ui/traffic_readout.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <span>
#include <type_traits>

namespace {
namespace net = oa::netgame;

// clang-format off
inline constexpr oa::test::ReferenceCases reference_file{"src/kingdoms/netgame/transport/tests/cases/rates_and_buffers_test.txt"};

enum BuffersBuffer : int8_t { buffers_state };

struct BuffersCase {
    oa::test::Ref self{};
    oa::test::Ref result{};
    /// Index into buffers_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into buffers_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum BuffersCalled : uint8_t { buffers_calls_allocate };

inline const auto& buffers_cases = reference_file.cases<BuffersCase, 1>("buffers");
inline const auto& buffers_changes = reference_file.changes<37>("buffers");
inline const auto& buffers_calls = reference_file.calls<BuffersCalled, 1, 4>("buffers");

enum DisposeBuffer : int8_t { dispose_state };

struct DisposeCase {
    oa::test::Ref self{};
    uint32_t state_decoded{};
    uint32_t state_stage{};
    uint32_t state_frame{};
    uint32_t state_work{};
    /// Index into dispose_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum DisposeCalled : uint8_t { dispose_calls_release };

inline const auto& dispose_cases = reference_file.cases<DisposeCase, 1>("dispose");
inline const auto& dispose_calls = reference_file.calls<DisposeCalled, 1, 4>("dispose");

enum RatesBuffer : int8_t { rates_outgoing, rates_incoming };

struct RatesCase {
    oa::test::Ref send{};
    oa::test::Ref receive{};
    uint32_t last{};
    uint32_t sent{};
    uint32_t received{};
    uint32_t prior_sent{};
    uint32_t prior_received{};
    uint32_t send_rate{};
    uint32_t receive_rate{};
    bool last_written{};
    uint32_t last_after{};
    bool sent_written{};
    uint32_t sent_after{};
    bool received_written{};
    uint32_t received_after{};
    bool prior_sent_written{};
    uint32_t prior_sent_after{};
    bool prior_received_written{};
    uint32_t prior_received_after{};
    bool send_rate_written{};
    uint32_t send_rate_after{};
    bool receive_rate_written{};
    uint32_t receive_rate_after{};
    /// Index into rates_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into rates_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum RatesCalled : uint8_t { rates_calls_clock };

inline const auto& rates_cases = reference_file.cases<RatesCase, 5>("rates");
inline const auto& rates_changes = reference_file.changes<40>("rates");
inline const auto& rates_calls = reference_file.calls<RatesCalled, 1, 5>("rates");

// clang-format on

/// Applies one case to the original contents, retaining every unchanged byte.
template <class Image, class Case, class Changes>
void apply_changes(Image& image, const Case& sample, const Changes& changes, int buffer) {
    auto bytes = std::as_writable_bytes(std::span{&image, 1});
    for (const auto& change :
         std::span{changes}.subspan(sample.first_change, sample.change_count)) {
        if (change.buffer == buffer)
            bytes[change.offset] = static_cast<std::byte>(change.value);
    }
}

template <class T>
bool same(const T& a, const T& b) {
    static_assert(std::is_trivially_copyable_v<T>);
    return std::memcmp(&a, &b, sizeof(T)) == 0;
}

template <class T>
T marked() {
    T value{};
    auto bytes = std::as_writable_bytes(std::span{&value, 1});
    std::fill(bytes.begin(), bytes.end(), std::byte{0xa5});
    return value;
}

void check_rates() {
    using net::TrafficStats;
    constexpr oa::ui::traffic_readout::Counters counters{
        {offsetof(TrafficStats, sent_bytes)},
        {offsetof(TrafficStats, received_bytes)},
        {offsetof(TrafficStats, rates.sampled_sent_bytes)},
        {offsetof(TrafficStats, rates.sampled_received_bytes)},
        {offsetof(TrafficStats, rates.send_rate)},
        {offsetof(TrafficStats, rates.receive_rate)},
        {offsetof(TrafficStats, rates.sample_time)}
    };
    for (const auto& c : rates_cases) {
        TrafficStats stats{};
        stats.sent_bytes = c.sent;
        stats.received_bytes = c.received;
        stats.rates = {c.last, c.prior_sent, c.prior_received, c.send_rate, c.receive_rate};
        auto expected = stats;
        if (c.last_written)
            expected.rates.sample_time = c.last_after;
        if (c.prior_sent_written)
            expected.rates.sampled_sent_bytes = c.prior_sent_after;
        if (c.prior_received_written)
            expected.rates.sampled_received_bytes = c.prior_received_after;
        if (c.send_rate_written)
            expected.rates.send_rate = c.send_rate_after;
        if (c.receive_rate_written)
            expected.rates.receive_rate = c.receive_rate_after;
        auto outgoing = marked<uint32_t>();
        auto incoming = marked<uint32_t>();
        apply_changes(outgoing, c, rates_changes, rates_outgoing);
        apply_changes(incoming, c, rates_changes, rates_incoming);
        uint32_t sent{}, received{};
        OA_CHECK(c.call_count == 1);
        const auto now = static_cast<uint32_t>(rates_calls[c.first_call].result.offset);
        oa::ui::traffic_readout::sample_rates(
            reinterpret_cast<uint8_t*>(&stats), sizeof(stats), counters, now, &sent, &received
        );
        OA_CHECK(sent == outgoing);
        OA_CHECK(received == incoming);
        OA_CHECK(same(stats, expected));
    }
}

#pragma pack(push, 1)

struct CondenserState {
    uint32_t decoded{};
    uint32_t reserved{};
    uint32_t retry{};
    uint32_t length{};
    uint32_t stage{};
    uint32_t work{};
    uint32_t frame{};
    uint8_t pending{};
    uint32_t staged{};
    uint32_t target{};
};

#pragma pack(pop)
OA_ASSERT_SIZE(CondenserState, 37);
OA_ASSERT_OFFSET(CondenserState, decoded, 0);
OA_ASSERT_OFFSET(CondenserState, reserved, 4);
OA_ASSERT_OFFSET(CondenserState, retry, 8);
OA_ASSERT_OFFSET(CondenserState, length, 12);
OA_ASSERT_OFFSET(CondenserState, stage, 16);
OA_ASSERT_OFFSET(CondenserState, work, 20);
OA_ASSERT_OFFSET(CondenserState, frame, 24);
OA_ASSERT_OFFSET(CondenserState, pending, 28);
OA_ASSERT_OFFSET(CondenserState, staged, 29);
OA_ASSERT_OFFSET(CondenserState, target, 33);

void check_buffers() {
    for (const auto& c : buffers_cases) {
        auto state = marked<CondenserState>();
        apply_changes(state, c, buffers_changes, buffers_state);
        net::Condenser condenser{};
        condenser.retry_pending = true;
        condenser.decoded_length = 19;
        condenser.staged_length = 31;
        condenser.target_id = 43;
        net::condenser_init(&condenser);
        OA_CHECK(condenser.retry_pending == (state.retry != 0));
        OA_CHECK(condenser.decoded_length == state.length);
        OA_CHECK(condenser.staged_length == state.staged);
        OA_CHECK(condenser.target_id == state.target);
        const uint32_t ids[] = {state.decoded, state.stage, state.frame, state.work};
        const size_t sizes[] = {
            sizeof condenser.decoded, sizeof condenser.staged, sizeof condenser.frame, 2800
        };
        OA_CHECK(c.call_count == 4);
        for (size_t i = 0; i < c.call_count; ++i) {
            const auto& call = buffers_calls[c.first_call + i];
            OA_CHECK(call.result.offset == ids[i]);
            OA_CHECK(call.arguments[0].offset == static_cast<int64_t>(sizes[i]));
        }
    }
    // The shared condenser owns its arrays inline. No external allocation survives its scope.
    static_assert(std::is_trivially_destructible_v<net::Condenser>);
    for (const auto& c : dispose_cases) {
        const uint32_t ids[] = {c.state_decoded, c.state_stage, c.state_frame, c.state_work};
        OA_CHECK(c.call_count == 4);
        for (size_t i = 0; i < c.call_count; ++i)
            OA_CHECK(dispose_calls[c.first_call + i].arguments[0].offset == ids[i]);
    }
}

} // namespace

int main() {
    check_rates();
    check_buffers();
    return oa::test::check_exit_status();
}
