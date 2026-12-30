// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

/// @file
/// Takes the sealed datagrams out of a relay log, for tests that record them again.

#pragma once

#include "oa/kingdoms/netgame/records.hpp"
#include "oa/kingdoms/session/recording/recording_walk.hpp"
#include "oa/test/check.hpp"
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <span>
#include <vector>

namespace oa::test::relay {

namespace recording = oa::kingdoms::session::recording;

/// Reads a whole file.
/// @param path the file
/// @return its bytes, none when it cannot be read
inline std::vector<uint8_t> read_bytes(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), {}};
}

/// One sealed datagram of a relay log.
struct Datagram {
    uint32_t from{};
    uint32_t to{};
    std::vector<uint8_t> sealed;
};

/// Opens a relay log and takes out its datagrams, in order.
/// @param log the log, compressed
/// @return every datagram with its sender and recipient
inline std::vector<Datagram> datagrams(const std::filesystem::path& log) {
    std::vector<uint8_t> blob;
    std::vector<recording::Cgr1Record> payloads;
    OA_CHECK(recording::inflate_recording(read_bytes(log), blob));
    OA_CHECK(recording::parse_cgr1(blob, payloads));
    std::vector<Datagram> found;
    recording::Frames frames;

    struct Sink {
        recording::Frames* frames;
        std::vector<Datagram>* found;
    } sink{&frames, &found};

    frames.hook = &sink;
    frames.deliver = [](void* hook, std::span<const uint8_t> sealed) {
        const auto& to = *static_cast<Sink*>(hook);
        to.found->push_back({to.frames->sender, to.frames->target, {sealed.begin(), sealed.end()}});
        return true;
    };
    const auto layout = oa::kingdoms::netgame::records::kingdoms_record_layout();
    recording::CaptureCounts counts;
    for (const auto& payload : payloads)
        OA_CHECK(
            recording::split_capture_payload(
                payload.payload,
                &layout,
                counts,
                recording::CaptureFraming::relay,
                [](std::span<const uint8_t>) { return true; },
                frames
            )
        );
    return found;
}

} // namespace oa::test::relay
