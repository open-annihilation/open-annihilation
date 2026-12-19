// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// One reader for a CGR1 relay recording: a short header, then timed payloads.

#pragma once

#include "oa/base/zstd/zstd.hpp"
#include "oa/netgame/transport/wire.hpp"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <span>
#include <vector>

namespace oa::test {

struct Cgr1Record {
    uint32_t delta{};
    uint8_t direction{};
    std::vector<uint8_t> payload;
};

/// Reads one CGR1 blob into timed payloads. A short or damaged blob is refused.
inline bool parse_cgr1(std::span<const uint8_t> blob, std::vector<Cgr1Record>& out) {
    if (blob.size() < 28 || std::memcmp(blob.data(), "CGR1", 4) != 0)
        return false;
    if (oa::netgame::load_u16(blob.data() + 4) != 1)
        return false;
    const auto game_len = oa::netgame::load_u16(blob.data() + 8);
    const auto player_len = oa::netgame::load_u16(blob.data() + 10);
    std::size_t at = 28;
    if (at + game_len + player_len > blob.size())
        return false;
    at += static_cast<std::size_t>(game_len) + player_len;
    at += (4 - (at % 4)) % 4;
    out.clear();
    while (at < blob.size()) {
        if (blob.size() - at < 8)
            return false;
        Cgr1Record record;
        record.delta = oa::netgame::load_u32(blob.data() + at);
        record.direction = blob[at + 4];
        const auto plen = oa::netgame::load_u16(blob.data() + at + 6);
        at += 8;
        if (blob.size() - at < plen)
            return false;
        record.payload.assign(
            blob.begin() + static_cast<std::ptrdiff_t>(at),
            blob.begin() + static_cast<std::ptrdiff_t>(at + plen)
        );
        at += plen;
        out.push_back(std::move(record));
    }
    return true;
}

/// The most a captured recording may expand to. A frame that names more is refused.
inline constexpr std::size_t kRecordingExpandLimit = 64u * 1024u * 1024u;

/// Expands one zstd frame. An empty result or a damaged frame is refused.
inline bool inflate_recording(std::span<const uint8_t> frame, std::vector<uint8_t>& out) {
    const auto named = oa::base::zstd::content_size(frame, kRecordingExpandLimit);
    if (named.ok()) {
        out.resize(named.bytes);
        const auto written = oa::base::zstd::decompress(frame, out);
        if (!written.ok())
            return false;
        out.resize(written.bytes);
        return !out.empty();
    }
    if (named.error != oa::base::zstd::Error::size_unknown)
        return false;
    out.assign(1u << 20, 0);
    for (;;) {
        const auto written = oa::base::zstd::decompress(frame, out);
        if (written.ok()) {
            out.resize(written.bytes);
            return !out.empty();
        }
        if (written.error != oa::base::zstd::Error::buffer_too_small ||
            out.size() >= kRecordingExpandLimit)
            return false;
        const auto grown = out.size() * 2;
        out.resize(grown > kRecordingExpandLimit ? kRecordingExpandLimit : grown);
    }
}

} // namespace oa::test
