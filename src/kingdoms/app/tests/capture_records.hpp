// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Shared capture reader for the battle-room tests. Walks a classic Ethernet
// capture through `recording::read_pcap_records` and identifies the host IPv4
// address from the first setup record whose host byte is nonzero.

#pragma once

#include "oa/kingdoms/core/game.h"
#include "oa/kingdoms/netgame/records.hpp"
#include "oa/kingdoms/session/recording/recording_walk.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <span>
#include <utility>
#include <vector>

namespace oa::kingdoms::app::test_capture {

/// Records read from one capture, with the host machine's IPv4 address.
struct CaptureRecords {
    std::array<uint8_t, 4> host_ip{};
    std::vector<std::pair<std::array<uint8_t, 4>, std::vector<uint8_t>>> records;
};

/// Reads every DirectPlay record from a classic Ethernet capture and finds the
/// host IPv4 address without relying on a fixed address.
[[nodiscard]] inline bool
read_room_capture(const std::filesystem::path& path, CaptureRecords& out) {
    std::ifstream in(path, std::ios::binary);
    if (!in)
        return false;
    const std::vector<uint8_t> bytes{std::istreambuf_iterator<char>(in), {}};
    const auto layout = netgame::records::kingdoms_record_layout();
    session::recording::CaptureCounts counts{};
    session::recording::Frames frames;
    out.records.clear();
    if (!session::recording::read_pcap_records(
            bytes,
            &layout,
            counts,
            [&](std::span<const uint8_t> record) {
                if (frames.direction == 0 &&
                    std::memcmp(frames.packet_source, frames.source, sizeof frames.source) != 0)
                    return false;
                std::array<uint8_t, 4> source{};
                std::copy_n(frames.packet_source, source.size(), source.begin());
                out.records.push_back({source, {record.begin(), record.end()}});
                return true;
            },
            frames
        ))
        return false;
    constexpr uint8_t setup = 0x1e;
    for (const auto& [source, record] : out.records) {
        if (record.size() == sizeof(KingdomsPlayerInfo) + 1 && record[0] == setup &&
            record[1 + offsetof(KingdomsPlayerInfo, host)] != 0) {
            out.host_ip = source;
            return true;
        }
    }
    return false;
}

} // namespace oa::kingdoms::app::test_capture
