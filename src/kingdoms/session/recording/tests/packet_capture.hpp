// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

/// @file
/// Reads the packet captures of two-player rooms, for tests, and turns one into a recording
/// the game plays. The game itself reads no captures.

#pragma once

#include "oa/kingdoms/session/recording/game_file.hpp"
#include "oa/kingdoms/session/recording/recording_walk.hpp"
#include "oa/netgame/transport/dplay/protocol.hpp"
#include "oa/netgame/transport/frame.hpp"
#include "oa/test/check.hpp"
#include "oa/test/scratch_directory.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <optional>
#include <span>
#include <vector>

namespace oa::test::capture {

namespace recording = oa::kingdoms::session::recording;

/// The first four bytes of a classic little-endian capture.
inline constexpr uint32_t magic = 0xa1b2c3d4;

/// What a walk of a capture met.
struct Counts : recording::CaptureCounts {
    int datagrams{};     ///< UDP payloads taken
    int rejected{};      ///< payloads the caller refused
    int truncated{};     ///< packets cut short, or whose lengths do not fit
    int other_udp{};     ///< UDP to other ports
    int other_packets{}; ///< packets of other protocols, or without game data
};

/// The game's bytes in one packet.
struct Payload {
    /// The bytes: one datagram with its player ids, or whole stream messages.
    std::span<const uint8_t> bytes{};
    /// How they are split: `datagram` for UDP, `stream` for TCP.
    recording::CaptureFraming framing{};
    /// The IPv4 address that sent the packet.
    std::array<uint8_t, 4> source{};
    /// 0 for the first address in the file, 1 for the other.
    uint8_t direction{};
};

/// Reads one big-endian 16-bit word at `at`.
inline uint16_t network_word(std::span<const uint8_t> bytes, std::size_t at) {
    return static_cast<uint16_t>((bytes[at] << 8) | bytes[at + 1]);
}

/// Finds the game's bytes in one captured Ethernet packet, and counts a packet without any.
/// @param packet the whole packet
/// @param[in,out] counts what was met so far
/// @param[in,out] first the first address of the file, once a packet named it
/// @return the payload, or nothing
inline std::optional<Payload> game_payload(
    std::span<const uint8_t> packet, Counts& counts, std::optional<std::array<uint8_t, 4>>& first
) {
    namespace dplay = oa::netgame::dplay;
    constexpr std::size_t ethernet = 14;
    constexpr uint16_t ipv4 = 0x0800;
    constexpr uint16_t fragments = 0x3fff;
    constexpr uint8_t udp = 17;
    constexpr uint8_t tcp = 6;
    const auto none = [](int& count) {
        ++count;
        return std::nullopt;
    };
    if (packet.size() < ethernet)
        return none(counts.truncated);
    if (network_word(packet, 12) != ipv4)
        return none(counts.other_packets);
    const auto ip = packet.subspan(ethernet);
    if (ip.size() < 20)
        return none(counts.truncated);
    const std::size_t header = (ip[0] & 15u) * 4;
    const auto length = network_word(ip, 2);
    if ((ip[0] >> 4) != 4 || header < 20 || length < header || length > ip.size() ||
        (network_word(ip, 6) & fragments) != 0)
        return none(counts.truncated);
    const auto data = ip.subspan(header, length - header);
    if (ip[9] != udp && ip[9] != tcp)
        return none(counts.other_packets);
    if (data.size() < (ip[9] == udp ? 8u : 20u))
        return none(counts.truncated);
    Payload payload;
    std::copy_n(ip.data() + 12, payload.source.size(), payload.source.begin());
    if (!first)
        first = payload.source;
    payload.direction = payload.source == *first ? 0 : 1;
    const auto destination = network_word(data, 2);
    if (ip[9] == udp) {
        const auto size = network_word(data, 4);
        if (size < 8 || size > data.size())
            return none(counts.truncated);
        if (destination < dplay::datagram_port_first || destination > dplay::datagram_port_last)
            return none(counts.other_udp);
        payload.framing = recording::CaptureFraming::datagram;
        payload.bytes = data.subspan(8, size - 8);
        return payload;
    }
    const std::size_t start = (data[12] >> 4) * 4u;
    if (start < 20 || start > data.size())
        return none(counts.truncated);
    if (start == data.size() || destination < dplay::stream_port_first ||
        destination > dplay::stream_port_last)
        return none(counts.other_packets);
    payload.framing = recording::CaptureFraming::stream;
    payload.bytes = data.subspan(start);
    return payload;
}

/// Walks a classic little-endian Ethernet capture. Only the captured length advances it.
/// @param bytes the whole file
/// @param[in,out] counts what the walk met
/// @param on_payload called with each Payload; false counts it as rejected
/// @return false when the file is no such capture or ends inside a packet
template <class OnPayload>
[[nodiscard]] bool
each_payload(std::span<const uint8_t> bytes, Counts& counts, OnPayload&& on_payload) {
    constexpr std::size_t file_header = 24;
    constexpr std::size_t packet_header = 16;
    if (bytes.size() < file_header || oa::netgame::load_u32(bytes.data()) != magic ||
        oa::netgame::load_u16(bytes.data() + 4) != 2 ||
        oa::netgame::load_u16(bytes.data() + 6) != 4 ||
        oa::netgame::load_u32(bytes.data() + 20) != 1)
        return false;
    std::optional<std::array<uint8_t, 4>> first;
    bytes = bytes.subspan(file_header);
    while (!bytes.empty()) {
        if (bytes.size() < packet_header)
            return false;
        const auto saved = oa::netgame::load_u32(bytes.data() + 8);
        const auto original = oa::netgame::load_u32(bytes.data() + 12);
        bytes = bytes.subspan(packet_header);
        if (saved > bytes.size() || saved > original)
            return false;
        if (saved < original) {
            ++counts.truncated;
        } else if (const auto payload = game_payload(bytes.first(saved), counts, first)) {
            if (!on_payload(*payload))
                ++counts.rejected;
            else if (payload->framing == recording::CaptureFraming::datagram)
                ++counts.datagrams;
        }
        bytes = bytes.subspan(saved);
    }
    return true;
}

/// Walks a capture and splits it into game records.
/// @param bytes the whole file
/// @param layout the record sizes
/// @param[in,out] counts what the walk met
/// @param on_record called with each record's bytes; false rejects its payload
/// @return false when the file is no such capture or ends inside a packet
template <class OnRecord>
[[nodiscard]] bool read_records(
    std::span<const uint8_t> bytes,
    const oa::netgame::RecordLayout* layout,
    Counts& counts,
    OnRecord&& on_record
) {
    recording::Frames frames;
    return each_payload(bytes, counts, [&](const Payload& payload) {
        return recording::split_capture_payload(
            payload.bytes, layout, counts, payload.framing, on_record, frames
        );
    });
}

/// Turns a capture into a recording the game plays. A relay log's payloads have the form of a
/// capture's, so each becomes one relayed chunk. The file is written beside its place and then
/// moved there, so a check that reads it while another run makes it again finds a whole one.
/// @param capture the capture
/// @param file where the recording goes
inline void
write_recording(const std::filesystem::path& capture, const std::filesystem::path& file) {
    namespace game_file = recording::game_file;
    std::ifstream in(capture, std::ios::binary);
    const std::vector<uint8_t> bytes{std::istreambuf_iterator<char>(in), {}};
    std::vector<uint8_t> made;
    game_file::put_header({}, made);
    Counts counts;
    OA_CHECK(each_payload(bytes, counts, [&](const Payload& payload) {
        game_file::put_chunk(
            {.kind = game_file::ChunkKind::relayed,
             .direction = payload.direction,
             .payload = payload.bytes},
            made
        );
        return true;
    }));
    // A folder of its own beside the file: two runs never write to the same one.
    const auto beside = make_scratch_directory(std::filesystem::absolute(file).string());
    std::ofstream out(beside / "made", std::ios::binary);
    out.write(
        reinterpret_cast<const char*>(made.data()), static_cast<std::streamsize>(made.size())
    );
    out.close();
    OA_CHECK(static_cast<bool>(out));
    std::error_code error;
    std::filesystem::rename(beside / "made", file, error);
    OA_CHECK(!error);
    std::filesystem::remove_all(beside, error);
}

/// A capture as a recording, on disk for as long as this lives.
class Recording {
  public:

    /// Writes the recording into a scratch folder.
    /// @param capture the capture
    explicit Recording(const std::filesystem::path& capture)
        : folder_(make_scratch_directory("kingdoms-capture")), file_(folder_ / "capture.tkd") {
        write_recording(capture, file_);
    }

    /// Removes the folder.
    ~Recording() {
        std::error_code error;
        std::filesystem::remove_all(folder_, error);
    }

    Recording(const Recording&) = delete;
    Recording& operator=(const Recording&) = delete;

    /// @return the recording's file
    [[nodiscard]] const std::filesystem::path& file() const noexcept { return file_; }

  private:

    std::filesystem::path folder_;
    std::filesystem::path file_;
};

} // namespace oa::test::capture
