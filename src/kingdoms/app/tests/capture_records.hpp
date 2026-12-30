// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Shared capture reader for the battle-room tests. Walks a classic Ethernet
// capture through `oa::test::capture::each_payload` and identifies the host IPv4
// address from the first setup record whose host byte is nonzero.

#pragma once

#include "oa/kingdoms/core/game.h"
#include "oa/kingdoms/netgame/records.hpp"
#include "packet_capture.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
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
    oa::test::capture::Counts counts;
    session::recording::Frames frames;
    out.records.clear();
    const auto take = [&](const oa::test::capture::Payload& payload) {
        return session::recording::split_capture_payload(
            payload.bytes,
            &layout,
            counts,
            payload.framing,
            [&](std::span<const uint8_t> record) {
                out.records.push_back({payload.source, {record.begin(), record.end()}});
                return true;
            },
            frames
        );
    };
    if (!oa::test::capture::each_payload(bytes, counts, take))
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
