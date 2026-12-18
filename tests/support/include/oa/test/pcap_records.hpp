// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// One walk of a classic Ethernet capture into game records. The transport
// corpus test and the record codec test both use it.

#pragma once

#include "oa/netgame/dplay.hpp"
#include "oa/netgame/dplay/protocol.hpp"
#include "oa/netgame/network.hpp"
#include "oa/netgame/transport/frame.hpp"
#include "oa/netgame/transport/wire.hpp"

#include <cstddef>
#include <cstdint>
#include <span>
#include <utility>

namespace oa::test {

struct CaptureCounts {
    int datagrams{};
    int streams{};
    int records{};
    int control{};
    int other_udp{};
    int other_packets{};
    int truncated{};
    int rejected{};
};

enum class CaptureFraming { relay, datagram, stream };

inline constexpr uint32_t kPcapMagic = 0xa1b2c3d4;

namespace pcap_detail {

/// Reads one big-endian 16-bit field from a packet header.
inline uint16_t network_word(std::span<const uint8_t> bytes, std::size_t at) {
    return static_cast<uint16_t>((bytes[at] << 8) | bytes[at + 1]);
}

/// Walks the records in one unwrapped frame. `on_record` returns false to stop.
template <class OnRecord>
bool walk_frame(
    const uint8_t* frame,
    std::size_t size,
    const oa::netgame::RecordLayout* layout,
    int32_t* sequence,
    int* total,
    bool relay,
    OnRecord&& on_record
) {
    namespace net = oa::netgame;
    if (size < net::frame_header_bytes)
        return false;
    if (sequence != nullptr)
        *sequence = static_cast<int32_t>(net::load_u32(frame));
    std::size_t at = net::frame_header_bytes;
    int records = 0;
    while (at < size) {
        uint16_t length = 0;
        const auto error = net::record_wire_length(frame + at, size - at, &length, layout);
        if (relay && error == net::WireError::invalid_type)
            break;
        if (error != net::WireError::ok || at + length > size)
            return false;
        if (!on_record(std::span<const uint8_t>(frame + at, length)))
            return false;
        at += length;
        ++records;
    }
    if (total == nullptr)
        return records > 0;
    *total += records;
    return true;
}

/// Unwraps one frame and counts the records it holds.
template <class OnRecord>
bool count_frame_records(
    std::span<const uint8_t> frame,
    const oa::netgame::RecordLayout* layout,
    CaptureCounts& counts,
    CaptureFraming framing,
    OnRecord&& on_record
) {
    const auto opened = oa::netgame::network::unwrap_frame(frame);
    if (!opened.ok())
        return framing == CaptureFraming::relay;
    const auto& bytes = *opened.value;
    return walk_frame(
        bytes.data(),
        bytes.size(),
        layout,
        nullptr,
        &counts.records,
        framing == CaptureFraming::relay,
        std::forward<OnRecord>(on_record)
    );
}

/// Splits a datagram or stream payload into frames and records.
template <class OnRecord>
bool split_payload(
    std::span<const uint8_t> payload,
    const oa::netgame::RecordLayout* layout,
    CaptureCounts& counts,
    CaptureFraming framing,
    OnRecord&& on_record
) {
    namespace dplay = oa::netgame::dplay;
    const bool stream =
        framing == CaptureFraming::stream ||
        (framing == CaptureFraming::relay && payload.size() >= 4 &&
         (oa::netgame::load_u32(payload.data()) >> 20) == oa::netgame::dplay_envelope_token);
    if (!stream) {
        if (payload.size() < dplay::data_ids_bytes)
            return framing == CaptureFraming::relay;
        return count_frame_records(
            payload.subspan(dplay::data_ids_bytes),
            layout,
            counts,
            framing,
            std::forward<OnRecord>(on_record)
        );
    }
    while (!payload.empty()) {
        if (payload.size() < 4)
            return framing == CaptureFraming::relay;
        const auto declared = dplay::stream_message_size(payload.data());
        if (declared == 0 || declared > payload.size())
            return framing == CaptureFraming::relay;
        dplay::DataMessage message;
        const auto parsed = dplay::decode_stream_data(payload.data(), declared, &message);
        payload = payload.subspan(declared);
        if (parsed == dplay::ParseError::unsupported) {
            ++counts.control;
            continue;
        }
        if (parsed != dplay::ParseError::ok && framing == CaptureFraming::relay)
            continue;
        if (parsed != dplay::ParseError::ok || !count_frame_records(
                                                   {message.payload, message.payload_size},
                                                   layout,
                                                   counts,
                                                   framing,
                                                   std::forward<OnRecord>(on_record)
                                               ))
            return false;
        ++counts.streams;
    }
    return true;
}

/// Reads one Ethernet packet and counts the records in its game payload.
template <class OnRecord>
void read_packet(
    std::span<const uint8_t> packet,
    const oa::netgame::RecordLayout* layout,
    CaptureCounts& counts,
    OnRecord&& on_record
) {
    namespace dplay = oa::netgame::dplay;
    constexpr std::size_t ethernet = 14;
    constexpr uint16_t ipv4 = 0x0800;
    constexpr uint16_t fragments = 0x3fff;
    constexpr uint8_t udp = 17;
    constexpr uint8_t tcp = 6;
    if (packet.size() < ethernet) {
        ++counts.truncated;
        return;
    }
    if (network_word(packet, 12) != ipv4) {
        ++counts.other_packets;
        return;
    }
    const auto ip = packet.subspan(ethernet);
    if (ip.size() < 20) {
        ++counts.truncated;
        return;
    }
    const std::size_t header = (ip[0] & 15u) * 4;
    const auto length = network_word(ip, 2);
    if ((ip[0] >> 4) != 4 || header < 20 || length < header || length > ip.size() ||
        (network_word(ip, 6) & fragments) != 0) {
        ++counts.truncated;
        return;
    }
    const auto data = ip.subspan(header, length - header);
    if (ip[9] != udp && ip[9] != tcp) {
        ++counts.other_packets;
        return;
    }
    if (data.size() < (ip[9] == udp ? 8u : 20u)) {
        ++counts.truncated;
        return;
    }
    const auto destination = network_word(data, 2);
    if (ip[9] == udp) {
        const auto size = network_word(data, 4);
        if (size < 8 || size > data.size()) {
            ++counts.truncated;
            return;
        }
        if (destination < dplay::datagram_port_first || destination > dplay::datagram_port_last) {
            ++counts.other_udp;
            return;
        }
        if (split_payload(
                data.subspan(8, size - 8), layout, counts, CaptureFraming::datagram, on_record
            ))
            ++counts.datagrams;
        else
            ++counts.rejected;
        return;
    }
    const std::size_t start = (data[12] >> 4) * 4u;
    if (start < 20 || start > data.size()) {
        ++counts.truncated;
        return;
    }
    if (start == data.size() || destination < dplay::stream_port_first ||
        destination > dplay::stream_port_last) {
        ++counts.other_packets;
        return;
    }
    if (!split_payload(data.subspan(start), layout, counts, CaptureFraming::stream, on_record))
        ++counts.rejected;
}

} // namespace pcap_detail

/// Walks one frame body and calls `on_record` with each record. `on_record`
/// returns false to stop the walk.
template <class OnRecord>
bool walk_frame(
    const uint8_t* frame,
    std::size_t size,
    const oa::netgame::RecordLayout* layout,
    int32_t* sequence,
    int* total,
    bool relay,
    OnRecord&& on_record
) {
    return pcap_detail::walk_frame(
        frame, size, layout, sequence, total, relay, std::forward<OnRecord>(on_record)
    );
}

/// Splits one DirectPlay payload the way a relay log or a capture does.
template <class OnRecord>
bool split_capture_payload(
    std::span<const uint8_t> payload,
    const oa::netgame::RecordLayout* layout,
    CaptureCounts& counts,
    CaptureFraming framing,
    OnRecord&& on_record
) {
    return pcap_detail::split_payload(
        payload, layout, counts, framing, std::forward<OnRecord>(on_record)
    );
}

/// Reads a classic little-endian Ethernet PCAP. Only the captured length
/// advances the cursor, even when the recorder saved just the start of a packet.
template <class OnRecord>
bool read_pcap_records(
    std::span<const uint8_t> bytes,
    const oa::netgame::RecordLayout* layout,
    CaptureCounts& counts,
    OnRecord&& on_record
) {
    constexpr std::size_t file_header = 24;
    constexpr std::size_t packet_header = 16;
    if (bytes.size() < file_header || oa::netgame::load_u32(bytes.data()) != kPcapMagic ||
        oa::netgame::load_u16(bytes.data() + 4) != 2 ||
        oa::netgame::load_u16(bytes.data() + 6) != 4 ||
        oa::netgame::load_u32(bytes.data() + 20) != 1)
        return false;
    bytes = bytes.subspan(file_header);
    while (!bytes.empty()) {
        if (bytes.size() < packet_header)
            return false;
        const auto saved = oa::netgame::load_u32(bytes.data() + 8);
        const auto original = oa::netgame::load_u32(bytes.data() + 12);
        bytes = bytes.subspan(packet_header);
        if (saved > bytes.size() || saved > original)
            return false;
        if (saved < original)
            ++counts.truncated;
        else
            pcap_detail::read_packet(bytes.first(saved), layout, counts, on_record);
        bytes = bytes.subspan(saved);
    }
    return true;
}

} // namespace oa::test
