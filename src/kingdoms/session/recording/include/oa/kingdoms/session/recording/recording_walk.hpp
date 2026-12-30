// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// One walk of the payloads of a relay log or a recorded game. Callers that used
// to keep their own copy call this. Opening a sealed datagram goes through
// the Kingdoms condenser.

#pragma once

#include "oa/base/zstd/zstd.hpp"
#include "oa/kingdoms/session/recording.hpp"
#include "oa/netgame/transport/condenser.hpp"
#include "oa/netgame/transport/dplay/protocol.hpp"
#include "oa/netgame/transport/frame.hpp"
#include "oa/netgame/transport/wire.hpp"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <memory>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace oa::kingdoms::session::recording {

struct CaptureCounts {
    int streams{};
    int records{};
    int control{};
};

/// How a payload is split.
enum class CaptureFraming {
    relay,    ///< a datagram or stream messages; what does not split is passed over
    datagram, ///< one datagram with its player ids
    stream    ///< stream messages back to back
};

/// The most a captured recording may expand to. A frame that names more is refused.
inline constexpr std::size_t kRecordingExpandLimit = 64u * 1024u * 1024u;
/// Why a file past its limit is refused.
inline constexpr char kRecordingTooLarge[] = "This file is too large to be a replay.";

/// One timed payload from a relay log. `payload` views the blob passed to `parse_cgr1`.
struct Cgr1Record {
    uint32_t delta{};
    uint8_t direction{};
    std::span<const uint8_t> payload{};
};

/// Opens sealed datagrams for the walk. One instance serves a whole file.
class Frames {
  public:

    /// Builds the condenser this walk sends through.
    Frames();
    /// Releases that condenser.
    ~Frames();
    Frames(const Frames&) = delete;
    Frames& operator=(const Frames&) = delete;

    /// Opens one sealed datagram into `clear`. A seal that does not match is refused.
    ///
    /// @param sealed datagram, type byte first
    /// @param[out] clear opened body, including its sequence
    /// @return true when the condenser delivered a body
    [[nodiscard]] bool open(std::span<const uint8_t> sealed, std::vector<uint8_t>& clear);

    /// Sends an opened body again. `sent` is the datagram the condenser wrote.
    ///
    /// @param sealed captured datagram, used to choose stored or compressed
    /// @param clear opened body
    /// @param[out] sent datagram written by the send
    /// @return false when the body does not fit the stage or the send is refused
    [[nodiscard]] bool send_again(
        std::span<const uint8_t> sealed, std::span<const uint8_t> clear, std::vector<uint8_t>& sent
    );

    /// Set by the walk for the sealed datagram it is delivering.
    const uint8_t* base{};
    uint64_t frame_at{};
    uint32_t frame_size{};
    uint32_t delta{};
    uint8_t direction{};
    uint32_t sender{};
    uint32_t target{};

    /// When set, a sealed datagram is delivered here and not walked by record length.
    bool (*deliver)(void* hook, std::span<const uint8_t> sealed){};
    void* hook{};
    /// When set, a session message that carries no game data is given here whole.
    void (*session_message)(void* hook, std::span<const uint8_t> message){};

  private:

    struct Pipe;
    std::unique_ptr<Pipe> pipe_;
};

/// What a relay log says of its game.
struct Cgr1Header {
    uint64_t started_ms{}; ///< when the log starts, in milliseconds since 1970
    std::string game;      ///< the relay's id for the game
    std::string player;    ///< the player whose datagrams the log holds
};

/// Reads one CGR1 blob into timed payloads. A short or damaged blob is refused.
///
/// @param blob relay log after decompression
/// @param[out] out payloads in order; each views `blob`
/// @param[out] header what the log says of its game, when not null
/// @return false when the header or a payload length does not fit
inline bool parse_cgr1(
    std::span<const uint8_t> blob, std::vector<Cgr1Record>& out, Cgr1Header* header = nullptr
) {
    if (blob.size() < 28 || std::memcmp(blob.data(), "CGR1", 4) != 0)
        return false;
    if (oa::netgame::load_u16(blob.data() + 4) != 1)
        return false;
    const auto game_len = oa::netgame::load_u16(blob.data() + 8);
    const auto player_len = oa::netgame::load_u16(blob.data() + 10);
    std::size_t at = 28;
    if (at + game_len + player_len > blob.size())
        return false;
    if (header != nullptr) {
        const auto text = [&](std::size_t from, std::size_t size) {
            std::string value(reinterpret_cast<const char*>(blob.data() + from), size);
            while (!value.empty() && value.back() == '\0')
                value.pop_back();
            return value;
        };
        header->started_ms = oa::netgame::load_u32(blob.data() + 20) |
                             static_cast<uint64_t>(oa::netgame::load_u32(blob.data() + 24)) << 32;
        header->game = text(at, game_len);
        header->player = text(at + game_len, player_len);
    }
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
        record.payload = blob.subspan(at, plen);
        at += plen;
        out.push_back(record);
    }
    return true;
}

/// Tells whether bytes start a zstd frame, as a relay log stored compressed does.
[[nodiscard]] inline bool zstd_frame(std::span<const uint8_t> bytes) {
    return bytes.size() >= 4 && bytes[0] == 0x28 && bytes[1] == 0xb5 && bytes[2] == 0x2f &&
           bytes[3] == 0xfd;
}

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
        if (written.error != oa::base::zstd::Error::buffer_too_small) {
            out.clear();
            return false;
        }
        if (out.size() >= kRecordingExpandLimit)
            return false;
        const auto grown = out.size() * 2;
        out.resize(grown > kRecordingExpandLimit ? kRecordingExpandLimit : grown);
    }
}

/// Tells whether `inflate_recording` refused a frame because it expands past the limit.
/// @param frame the frame it refused
/// @param out what it left of the expanded bytes
/// @return the size the frame names, if any, and the limit; no limit when that was not why
[[nodiscard]] inline PastLimit
frame_past_limit(std::span<const uint8_t> frame, const std::vector<uint8_t>& out) {
    const auto named = oa::base::zstd::content_size(frame, std::numeric_limits<std::size_t>::max());
    if (named.ok() && named.bytes > kRecordingExpandLimit)
        return {.size = named.bytes, .limit = kRecordingExpandLimit};
    if (named.error == oa::base::zstd::Error::too_large ||
        (named.error == oa::base::zstd::Error::size_unknown && out.size() >= kRecordingExpandLimit))
        return {.limit = kRecordingExpandLimit};
    return {};
}

namespace walk_detail {

/// Walks one opened body. `on_record` returns false to stop.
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

/// Delivers one sealed datagram, or walks its records when nothing is waiting for it.
template <class OnRecord>
bool count_frame_records(
    std::span<const uint8_t> frame,
    const oa::netgame::RecordLayout* layout,
    CaptureCounts& counts,
    CaptureFraming framing,
    OnRecord&& on_record,
    Frames& frames
) {
    if (frames.deliver != nullptr) {
        frames.frame_at =
            frames.base == nullptr ? 0 : static_cast<uint64_t>(frame.data() - frames.base);
        frames.frame_size = static_cast<uint32_t>(frame.size());
        const bool sealed = !frame.empty() && (frame[0] == oa::netgame::condenser_type_stored ||
                                               frame[0] == oa::netgame::condenser_type_compressed);
        if (!sealed)
            return framing == CaptureFraming::relay;
        return frames.deliver(frames.hook, frame);
    }
    std::vector<uint8_t> clear;
    if (!frames.open(frame, clear))
        return framing == CaptureFraming::relay;
    return walk_detail::walk_frame(
        clear.data(),
        clear.size(),
        layout,
        nullptr,
        &counts.records,
        framing == CaptureFraming::relay,
        std::forward<OnRecord>(on_record)
    );
}

/// Splits one DirectPlay payload into the datagrams it carries.
template <class OnRecord>
bool split_payload(
    std::span<const uint8_t> payload,
    const oa::netgame::RecordLayout* layout,
    CaptureCounts& counts,
    CaptureFraming framing,
    OnRecord&& on_record,
    Frames& frames
) {
    namespace dplay = oa::netgame::dplay;
    const bool stream =
        framing == CaptureFraming::stream ||
        (framing == CaptureFraming::relay && payload.size() >= 4 &&
         (oa::netgame::load_u32(payload.data()) >> 20) == oa::netgame::dplay_envelope_token);
    if (!stream) {
        if (payload.size() < dplay::data_ids_bytes)
            return framing == CaptureFraming::relay;
        frames.sender = oa::netgame::load_u32(payload.data());
        frames.target = oa::netgame::load_u32(payload.data() + 4);
        return count_frame_records(
            payload.subspan(dplay::data_ids_bytes),
            layout,
            counts,
            framing,
            std::forward<OnRecord>(on_record),
            frames
        );
    }
    while (!payload.empty()) {
        if (payload.size() < 4)
            return framing == CaptureFraming::relay;
        const auto declared = dplay::stream_message_size(payload.data());
        if (declared == 0 || declared > payload.size())
            return framing == CaptureFraming::relay;
        dplay::DataMessage message;
        const auto whole = payload.first(declared);
        const auto parsed = dplay::decode_stream_data(payload.data(), declared, &message);
        payload = payload.subspan(declared);
        if (parsed == dplay::ParseError::unsupported) {
            ++counts.control;
            if (frames.session_message != nullptr)
                frames.session_message(frames.hook, whole);
            continue;
        }
        if (parsed != dplay::ParseError::ok && framing == CaptureFraming::relay)
            continue;
        if (parsed != dplay::ParseError::ok)
            return false;
        frames.sender = message.from_id;
        frames.target = message.to_id;
        if (!count_frame_records(
                {message.payload, message.payload_size},
                layout,
                counts,
                framing,
                std::forward<OnRecord>(on_record),
                frames
            ))
            return false;
        ++counts.streams;
    }
    return true;
}

} // namespace walk_detail

/// Walks one opened body and calls `on_record` with each record. `on_record` returns false to stop.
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
    return walk_detail::walk_frame(
        frame, size, layout, sequence, total, relay, std::forward<OnRecord>(on_record)
    );
}

/// Splits one DirectPlay payload the way `framing` says.
template <class OnRecord>
bool split_capture_payload(
    std::span<const uint8_t> payload,
    const oa::netgame::RecordLayout* layout,
    CaptureCounts& counts,
    CaptureFraming framing,
    OnRecord&& on_record,
    Frames& frames
) {
    return walk_detail::split_payload(
        payload, layout, counts, framing, std::forward<OnRecord>(on_record), frames
    );
}

} // namespace oa::kingdoms::session::recording
