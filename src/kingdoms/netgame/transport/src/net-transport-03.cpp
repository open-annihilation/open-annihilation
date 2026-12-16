// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/netgame/transport/receive.hpp"

#include "oa/kingdoms/netgame/records.hpp"
#include "oa/kingdoms/netgame/transport/condenser.hpp"

#include <algorithm>
#include <cstddef>

namespace oa::kingdoms::netgame::transport {
namespace net = oa::netgame;

namespace {

constexpr uint32_t build_increment = 0x11;
constexpr auto layout = [] {
    constexpr auto numbers = records::kingdoms_record_layout();
    net::RecordLayout result{
        numbers.first_type, numbers.last_type, numbers.self_sized_first, numbers.self_sized_last
    };
    std::ranges::copy(numbers.length, result.length);
    std::ranges::copy(numbers.phase, result.phase);
    return result;
}();

} // namespace

uint32_t net_join_version_word(uint32_t base) noexcept {
    return base + build_increment;
}

bool net_log_send_size(
    net::Condenser& condenser,
    const net::NetTransport& wire,
    net::TrafficStats& stats,
    uint32_t sender,
    uint32_t target,
    std::span<const uint8_t> frame,
    uint32_t stored_only,
    bool guaranteed,
    bool simulate_loss,
    int32_t loss_percent
) noexcept {
    if (!net_grow_datagram_buffer(condenser, target, frame))
        return false;
    return net_send_condenser_frame(
               condenser, wire, stats, sender, stored_only, guaranteed, simulate_loss, loss_percent
           ) == net::transport_result::ok;
}

net::PeerFrameState* net_find_player_frame(
    net::FrameReceiver& receiver, const KingdomsGame& game, uint32_t peer
) noexcept {
    receiver.players = {
        reinterpret_cast<const uint8_t*>(game.players),
        OA_KINGDOMS_PLAYER_COUNT,
        sizeof(KingdomsPlayer),
        offsetof(KingdomsPlayer, directplay_id)
    };
    return net::frame_receiver_find_peer(&receiver, peer);
}

net::WireError net_unpack_received_frame(
    net::PeerRecords& ring,
    std::span<const uint8_t> frame,
    int32_t tick,
    uint32_t sender,
    uint32_t target,
    bool fresh,
    net::UnpackOutcome& outcome
) noexcept {
    ring.record_layout = &layout;
    ring.remember_spread_base = true;
    return net::unpack_frame_records(
        &ring, frame.data(), frame.size(), tick, sender, target, fresh, &outcome
    );
}

std::span<const std::string_view> not_implemented_receive() noexcept {
    static constexpr std::string_view pending[] = {
        "net_alloc_send_buffer (retained send buffers)",
        "net_prepare_receive_buffer (restore parked storage)",
        "net_receive_into_ring (parked frames and packet pump)",
        "net_clear_player_frame (single slot and empty queue ids)",
        "net_init_player_frame (preserve existing ring indices)",
        "net_release_player_frame (release saved frame)",
        "net_reset_record_queue (replace ring)",
        "net_release_record_queue (release ring and copy)",
        "net_open_record_ring (reuse existing ring or allocate a new one)",
    };
    return pending;
}

} // namespace oa::kingdoms::netgame::transport
