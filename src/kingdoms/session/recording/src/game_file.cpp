// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Reads and writes the header and the chunks of a recorded Kingdoms game.

#include "oa/kingdoms/netgame/records/record_types.hpp"
#include "oa/kingdoms/session/recording/game_file.hpp"

#include "oa/base/bytes.hpp"
#include "oa/kingdoms/netgame/records.hpp"
#include "oa/netgame/transport/frame.hpp"

#include <algorithm>

namespace oa::kingdoms::session::recording::game_file {
namespace {

namespace bytes_of = oa::base::bytes;

constexpr char kCut[] = "The recording is incomplete.";
constexpr char kNewer[] = "The recording was made by a newer version of Open Annihilation.";

void put_u16(uint16_t value, std::vector<uint8_t>& out) {
    uint8_t raw[2];
    bytes_of::store_le16(raw, value);
    out.insert(out.end(), raw, raw + sizeof raw);
}

void put_u32(uint32_t value, std::vector<uint8_t>& out) {
    uint8_t raw[4];
    bytes_of::store_le32(raw, value);
    out.insert(out.end(), raw, raw + sizeof raw);
}

} // namespace

bool BroadcastCopies::repeated(
    uint32_t tick, uint32_t from, uint32_t to, std::span<const uint8_t> frame
) {
    namespace net = oa::netgame;
    if (to == net::broadcast_destination_id || frame.size() <= net::frame_header_bytes ||
        frame.size() > net::max_send_frame_bytes ||
        net::load_u32(frame.data()) != static_cast<uint32_t>(net::unicast_frame_sequence))
        return false;
    // Only broadcasts may be folded. Two gifts of the same amount to
    // different players, for instance, must both reach the battle.
    constexpr auto layout = netgame::records::kingdoms_record_layout();
    namespace record_type = netgame::records::record_type;
    auto rest = frame.subspan(net::frame_header_bytes);
    while (!rest.empty()) {
        const auto type = rest.front();
        if (!(type >= record_type::spawn && type <= record_type::feature) &&
            !(type >= record_type::script && type <= record_type::completion) &&
            type != record_type::unit_position && type != record_type::unit_state)
            return false;
        uint16_t length{};
        if (net::record_wire_length(rest.data(), rest.size(), &length, &layout) !=
                net::WireError::ok ||
            !length || length > rest.size())
            return false;
        rest = rest.subspan(length);
    }
    if (tick != tick_) {
        sent_.clear();
        tick_ = tick;
    }
    for (const auto& sent : sent_)
        if (sent.sender == from && std::ranges::equal(sent.bytes, frame))
            return sent.recipient != to;
    if (sent_.size() < net::record_queue_capacity)
        sent_.push_back({from, to, {frame.begin(), frame.end()}});
    return false;
}

bool recognised(std::span<const uint8_t> bytes) noexcept {
    return bytes.size() >= sizeof magic && std::equal(magic, magic + sizeof magic, bytes.begin());
}

void put_header(const Header& header, std::vector<uint8_t>& out) {
    const auto start = out.size();
    out.insert(out.end(), magic, magic + sizeof magic);
    put_u16(version, out);
    put_u16(0, out); // the header's size, known once the texts are written
    put_u32(static_cast<uint32_t>(header.started_ms), out);
    put_u32(static_cast<uint32_t>(header.started_ms >> 32), out);
    for (const auto* text :
         {&header.map, &header.game, &header.player, &header.mod, &header.engine}) {
        const auto size = std::min(text->size(), text_limit);
        put_u16(static_cast<uint16_t>(size), out);
        out.insert(out.end(), text->begin(), text->begin() + static_cast<std::ptrdiff_t>(size));
    }
    bytes_of::store_le16(out.data() + start + 6, static_cast<uint16_t>(out.size() - start));
}

const char* take_header(std::span<const uint8_t> bytes, Header& header, std::size_t& at) {
    if (bytes.size() < header_bytes)
        return kCut;
    if (bytes_of::load_le16(bytes.data() + 4) > version)
        return kNewer;
    const std::size_t size = bytes_of::load_le16(bytes.data() + 6);
    if (size < header_bytes || size > bytes.size())
        return kCut;
    header.started_ms = bytes_of::load_le32(bytes.data() + 8) |
                        static_cast<uint64_t>(bytes_of::load_le32(bytes.data() + 12)) << 32;
    auto rest = bytes.first(size).subspan(header_bytes);
    for (auto* text : {&header.map, &header.game, &header.player, &header.mod, &header.engine}) {
        if (rest.size() < 2)
            return kCut;
        const std::size_t length = bytes_of::load_le16(rest.data());
        rest = rest.subspan(2);
        if (length > rest.size())
            return kCut;
        text->assign(reinterpret_cast<const char*>(rest.data()), length);
        rest = rest.subspan(length);
    }
    at = size;
    return nullptr;
}

void put_chunk(const Chunk& chunk, std::vector<uint8_t>& out) {
    out.push_back(static_cast<uint8_t>(chunk.kind));
    out.push_back(chunk.direction);
    put_u16(0, out);
    put_u32(chunk.ms, out);
    put_u32(chunk.tick, out);
    put_u32(static_cast<uint32_t>(chunk.payload.size()), out);
    out.insert(out.end(), chunk.payload.begin(), chunk.payload.end());
}

Next next_chunk(std::span<const uint8_t> bytes, std::size_t& at, Chunk& chunk) {
    const auto rest = bytes.subspan(std::min(at, bytes.size()));
    if (rest.empty())
        return Next::end;
    if (rest.size() < chunk_header_bytes)
        return Next::cut;
    const std::size_t size = bytes_of::load_le32(rest.data() + 12);
    if (size > chunk_limit)
        return Next::bad;
    if (size > rest.size() - chunk_header_bytes)
        return Next::cut;
    chunk.kind = static_cast<ChunkKind>(rest[0]);
    chunk.direction = rest[1];
    chunk.ms = bytes_of::load_le32(rest.data() + 4);
    chunk.tick = bytes_of::load_le32(rest.data() + 8);
    chunk.payload = rest.subspan(chunk_header_bytes, size);
    at += chunk_header_bytes + size;
    return Next::chunk;
}

std::vector<uint8_t> player_payload(uint32_t id, std::string_view name) {
    std::vector<uint8_t> out;
    put_u32(id, out);
    out.insert(out.end(), name.begin(), name.end());
    return out;
}

std::vector<uint8_t> datagram_payload(uint32_t from, uint32_t to, std::span<const uint8_t> sealed) {
    std::vector<uint8_t> out(2 * sizeof from);
    bytes_of::store_le32(out.data(), from);
    bytes_of::store_le32(out.data() + sizeof from, to);
    out.insert(out.end(), sealed.begin(), sealed.end());
    return out;
}

} // namespace oa::kingdoms::session::recording::game_file
