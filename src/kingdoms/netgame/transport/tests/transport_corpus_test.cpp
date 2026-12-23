// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Opens every sealed datagram in the recorded games, splits the frame, and
// sends it again.
//
// Compared with the capture: the resealed datagram, a stored datagram sent
// again, and a compressed datagram sent again. The compressed comparison is
// byte for byte, and it records the engine finding compressed-clear-tail.
// Compared inside the engine: net_decode_condenser_frame against unwrap_frame,
// the records against the opened frame, and a sent datagram opened again
// against that same frame.

#include "oa/kingdoms/netgame/transport/condenser.hpp"
#include "oa/kingdoms/netgame/transport/receive.hpp"

#include "oa/base/sha256.hpp"
#include "oa/netgame/network.hpp"
#include "oa/netgame/transport/dplay/engine.hpp"
#include "oa/netgame/transport/dplay/protocol.hpp"
#include "oa/netgame/transport/frame.hpp"
#include "oa/kingdoms/session/recording/recording_walk.hpp"
#include "oa/platform/files.hpp"
#include "oa/test/check.hpp"
#include "oa/test/game_data.hpp"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <span>
#include <string>
#include <vector>

namespace {

namespace net = oa::netgame;
namespace dplay = oa::netgame::dplay;
using oa::kingdoms::netgame::transport::net_decode_condenser_frame;
using oa::kingdoms::netgame::transport::net_log_send_size;
using oa::kingdoms::netgame::transport::net_unpack_received_frame;

constexpr int kTypeSlots = 0x2f;
constexpr int kLoadRecord = 0x26;
constexpr const char* kScenarios[] = {
    "2026-12-12-two-client-tcp",
    "two-player-aramon",
    "password",
    "chat",
    "team-change",
};

struct Scenario {
    const char* name{};
    bool four_load_records{};
    int pcaps{};
    int sealed{};
    int load_records{};
};

// Engine finding compressed-clear-tail. A compressed datagram sent again has
// the capture's length. Either every byte matches, or only the last byte
// differs: the literal slot after the end marker, which no receiver reads and
// which the checksum and the mask leave unchanged. The engine sends zero there
// when no earlier literal of the frame filled the slot; the original sends a
// leftover byte. The counts are the 24 captures of the eleven recorded scenes.
constexpr int kCompressedIdentical = 18889;
constexpr int kClearTailDifference = 9844;

struct Totals {
    int sealed{};
    int stored{};
    int compressed{};
    int resent{};
    int records{};
    int identical{};
    int clear_tail{};
    int types[kTypeSlots]{};
};

struct RelayPin {
    const char* file{};
    const char* digest{};
    int bytes{};
};

// Relay game 513a65dedcef72, the two sent streams, pinned by the file digest.
// The walk counts are that game once both streams are in the recordings directory.
constexpr int kRelaySealed = 3224;
constexpr int kRelayStored = 160;
constexpr int kRelayCompressed = 3064;
constexpr int kRelayIdentical = 2539;
constexpr int kRelayClearTail = 525;
constexpr int kRelayRecords = 37724;
constexpr RelayPin kRelayGame[] = {
    {"513a65dedcef72-steve-out.rec.zst",
     "6294c6105c3c47a50b859bd88cbcb45455581a0d65a3a1513bd6e9af9d310443",
     165110},
    {"513a65dedcef72-second-out.rec.zst",
     "1373a7b5ef77917726df04232503baa0004cf4a613131e18f728236d2caa2152",
     72024},
};

struct Pipe {
    std::unique_ptr<net::dplay::Engine> engine = std::make_unique<net::dplay::Engine>();
    net::session::Session session{};
    net::Condenser condenser{};
    net::TrafficStats stats{};

    Pipe() {
        session.initialized = true;
        session.backend.engine = engine.get();
    }
};

struct Sent {
    std::vector<uint8_t> bytes;
};

const std::filesystem::path* g_path = nullptr;

void fail(const char* what) {
    const std::string where =
        g_path == nullptr ? std::string("capture") : oa::platform::path_to_utf8(*g_path);
    std::fprintf(stderr, "%s: %s\n", where.c_str(), what);
    OA_CHECK(false);
}

bool same(std::span<const uint8_t> left, std::span<const uint8_t> right) {
    return left.size() == right.size() && std::equal(left.begin(), left.end(), right.begin());
}

uint32_t
capture_send(void* context, uint32_t, uint32_t, uint32_t, const uint8_t* data, uint32_t size) {
    auto& sent = *static_cast<Sent*>(context);
    sent.bytes.assign(data, data + size);
    return net::transport_result::ok;
}

void queue_sealed(net::dplay::Engine& engine, std::span<const uint8_t> sealed) {
    engine.queue_head = 0;
    engine.queue_count = 1;
    engine.bytes_start = 0;
    engine.bytes_end = static_cast<uint32_t>(sealed.size());
    engine.queue[0] = {1, 19, 0, static_cast<uint32_t>(sealed.size())};
    std::copy(sealed.begin(), sealed.end(), engine.queue_bytes);
}

/// True when the two datagrams differ only in their last byte, the unused
/// literal after the stream's end marker. The end marker is the two zero bytes
/// before it. The engine sends zero there when no earlier literal of the frame
/// filled that slot; the original sends whatever its scratch held.
bool clear_tail_difference(std::span<const uint8_t> sent, std::span<const uint8_t> captured) {
    constexpr auto tail = net::condenser_clear_tail_bytes;
    if (sent.size() != captured.size() || sent.size() < tail)
        return false;
    const auto last = sent.size() - 1;
    for (std::size_t i = 0; i < last; ++i) {
        if (sent[i] != captured[i])
            return false;
    }
    return sent[last] == 0 && captured[last] != 0 && sent[last - 1] == 0 && sent[last - 2] == 0;
}

/// Opens one sealed datagram. The receiver is compared with unwrap_frame.
bool open_sealed(Pipe& pipe, std::span<const uint8_t> sealed, std::vector<uint8_t>& clear) {
    if (sealed.size() > net::dplay::receive_queue_bytes) {
        fail("datagram exceeds the receive queue");
        return false;
    }
    const auto opened = net::network::unwrap_frame(sealed);
    if (!opened.ok()) {
        fail("sealed datagram does not open");
        return false;
    }
    const auto resealed = net::network::reencode_frame(sealed);
    if (!same(resealed, sealed)) {
        fail("resealed datagram differs from the capture");
        return false;
    }
    queue_sealed(*pipe.engine, sealed);
    net::condenser_init(&pipe.condenser);
    std::vector<uint8_t> buffer(std::max(sealed.size(), net::condenser_decoded_bytes));
    uint32_t size = static_cast<uint32_t>(buffer.size());
    auto status =
        net_decode_condenser_frame(pipe.condenser, pipe.session, pipe.stats, buffer.data(), size);
    if (status == net::transport_result::buffer_too_small && size > buffer.size() &&
        size <= (1u << 20)) {
        buffer.resize(size);
        size = static_cast<uint32_t>(buffer.size());
        status = net_decode_condenser_frame(
            pipe.condenser, pipe.session, pipe.stats, buffer.data(), size
        );
    }
    if (status != net::transport_result::ok || size == 0 || size > buffer.size()) {
        fail("receiver rejected a sealed datagram");
        return false;
    }
    clear.assign(buffer.begin(), buffer.begin() + size);
    if (!same(clear, *opened.value)) {
        fail("opened frame differs from the sealed body");
        return false;
    }
    return true;
}

bool rebuilds(std::span<const uint8_t> clear, Totals& totals, Scenario* scenario) {
    if (clear.size() < net::frame_header_bytes) {
        fail("opened frame has no sequence");
        return false;
    }
    auto ring = std::make_unique<net::PeerRecords>();
    net::UnpackOutcome outcome{};
    if (net_unpack_received_frame(*ring, clear, 0, 1, 19, false, outcome) != net::WireError::ok ||
        outcome != net::UnpackOutcome::unpacked) {
        fail("frame did not split");
        return false;
    }
    std::vector<uint8_t> rebuilt(clear.begin(), clear.begin() + net::frame_header_bytes);
    const uint8_t* data = nullptr;
    uint16_t length = 0;
    while (net::pop_due_record(ring.get(), 0, &data, &length)) {
        if (data == nullptr || length == 0) {
            fail("empty record");
            return false;
        }
        const auto type = data[0];
        if (type < kTypeSlots)
            ++totals.types[type];
        if (scenario != nullptr && type == kLoadRecord)
            ++scenario->load_records;
        rebuilt.insert(rebuilt.end(), data, data + length);
        ++totals.records;
    }
    if (!same(rebuilt, clear)) {
        fail("records do not rebuild the frame");
        return false;
    }
    return true;
}

bool send_again(
    Pipe& pipe, std::span<const uint8_t> sealed, std::span<const uint8_t> clear, Totals& totals
) {
    if (clear.size() + net::condenser_header_bytes > net::condenser_stage_bytes)
        return true;
    const bool stored = sealed[0] == net::condenser_type_stored;
    Sent sent{};
    const net::NetTransport wire{&sent, capture_send, nullptr};
    auto condenser = std::make_unique<net::Condenser>();
    net::TrafficStats stats{};
    if (!net_log_send_size(
            *condenser, wire, stats, 1, 19, clear, stored ? 1u : 0u, true, false, 0
        )) {
        fail("send did not accept the opened frame");
        return false;
    }
    ++totals.resent;
    if (stored) {
        if (!same(sent.bytes, sealed)) {
            fail("stored datagram differs from the capture");
            return false;
        }
    } else if (same(sent.bytes, sealed)) {
        ++totals.identical;
    } else if (clear_tail_difference(sent.bytes, sealed)) {
        ++totals.clear_tail;
    } else {
        fail("compressed datagram differs from the capture outside the clear tail");
        return false;
    }
    // The opened frame is the engine's own reading of what it just sent.
    std::vector<uint8_t> again{};
    if (!open_sealed(pipe, sent.bytes, again) || !same(again, clear)) {
        fail("sent datagram opens to a different frame");
        return false;
    }
    return true;
}

bool round_trip(Pipe& pipe, std::span<const uint8_t> sealed, Totals& totals, Scenario* scenario) {
    if (sealed.empty() ||
        (sealed[0] != net::condenser_type_stored && sealed[0] != net::condenser_type_compressed)) {
        fail("data port carried no sealed datagram");
        return false;
    }
    std::vector<uint8_t> clear{};
    if (!open_sealed(pipe, sealed, clear) || !rebuilds(clear, totals, scenario) ||
        !send_again(pipe, sealed, clear, totals))
        return false;
    ++totals.sealed;
    if (scenario != nullptr)
        ++scenario->sealed;
    if (sealed[0] == net::condenser_type_stored)
        ++totals.stored;
    else
        ++totals.compressed;
    return true;
}

/// Walks one TCP payload into the sealed datagrams it carries.
bool read_stream(Pipe& pipe, std::span<const uint8_t> payload, Totals& totals, Scenario* scenario) {
    while (!payload.empty()) {
        if (payload.size() < 4) {
            fail("stream ended inside a header");
            return false;
        }
        const auto declared = dplay::stream_message_size(payload.data());
        if (declared == 0 || declared > payload.size()) {
            fail("stream message does not fit its packet");
            return false;
        }
        dplay::DataMessage message{};
        const auto parsed = dplay::decode_stream_data(payload.data(), declared, &message);
        payload = payload.subspan(declared);
        if (parsed == dplay::ParseError::unsupported)
            continue;
        if (parsed != dplay::ParseError::ok) {
            fail("stream data did not decode");
            return false;
        }
        if (!round_trip(pipe, {message.payload, message.payload_size}, totals, scenario))
            return false;
    }
    return true;
}

uint16_t network_word(std::span<const uint8_t> bytes, std::size_t at) {
    return static_cast<uint16_t>((bytes[at] << 8) | bytes[at + 1]);
}

bool read_packet(Pipe& pipe, std::span<const uint8_t> packet, Totals& totals, Scenario* scenario) {
    constexpr std::size_t ethernet = 14;
    constexpr uint16_t ipv4 = 0x0800;
    constexpr uint16_t fragments = 0x3fff;
    constexpr uint8_t udp = 17;
    constexpr uint8_t tcp = 6;
    if (packet.size() < ethernet || network_word(packet, 12) != ipv4)
        return true;
    const auto ip = packet.subspan(ethernet);
    if (ip.size() < 20)
        return true;
    const std::size_t header = (ip[0] & 15u) * 4;
    const auto length = network_word(ip, 2);
    if ((ip[0] >> 4) != 4 || header < 20 || length < header || length > ip.size() ||
        (network_word(ip, 6) & fragments) != 0)
        return true;
    const auto data = ip.subspan(header, length - header);
    if (ip[9] != udp && ip[9] != tcp)
        return true;
    if (data.size() < (ip[9] == udp ? 8u : 20u))
        return true;
    const auto destination = network_word(data, 2);
    if (ip[9] == udp) {
        const auto size = network_word(data, 4);
        if (size < 8 || size > data.size())
            return true;
        if (destination < dplay::datagram_port_first || destination > dplay::datagram_port_last)
            return true;
        const auto payload = data.subspan(8, size - 8);
        if (payload.size() < dplay::data_ids_bytes) {
            fail("datagram has no player ids");
            return false;
        }
        return round_trip(pipe, payload.subspan(dplay::data_ids_bytes), totals, scenario);
    }
    const std::size_t start = (data[12] >> 4) * 4u;
    if (start < 20 || start > data.size())
        return true;
    if (start == data.size() || destination < dplay::stream_port_first ||
        destination > dplay::stream_port_last)
        return true;
    return read_stream(pipe, data.subspan(start), totals, scenario);
}

bool read_capture(Pipe& pipe, std::span<const uint8_t> bytes, Totals& totals, Scenario* scenario) {
    constexpr std::size_t file_header = 24;
    constexpr std::size_t packet_header = 16;
    if (bytes.size() < file_header ||
        net::load_u32(bytes.data()) != oa::kingdoms::session::recording::kPcapMagic ||
        net::load_u16(bytes.data() + 4) != 2 || net::load_u16(bytes.data() + 6) != 4 ||
        net::load_u32(bytes.data() + 20) != 1) {
        fail("capture is not a classic ethernet recording");
        return false;
    }
    bytes = bytes.subspan(file_header);
    while (!bytes.empty()) {
        if (bytes.size() < packet_header) {
            fail("capture ended inside a packet header");
            return false;
        }
        const auto saved = net::load_u32(bytes.data() + 8);
        const auto original = net::load_u32(bytes.data() + 12);
        bytes = bytes.subspan(packet_header);
        if (saved > bytes.size() || saved > original) {
            fail("capture packet length is inconsistent");
            return false;
        }
        if (saved == original && !read_packet(pipe, bytes.first(saved), totals, scenario))
            return false;
        bytes = bytes.subspan(saved);
    }
    return true;
}

Scenario* find_scenario(Scenario* scenarios, std::size_t count, const std::string& name) {
    for (std::size_t i = 0; i < count; ++i)
        if (name == scenarios[i].name)
            return &scenarios[i];
    return nullptr;
}

bool digest_matches(std::span<const uint8_t> bytes, const char* digest) {
    oa::base::sha256::Hasher hasher;
    oa::base::sha256::update(hasher, bytes);
    const auto hex = oa::base::sha256::to_hex(oa::base::sha256::finish(hasher));
    return std::memcmp(hex.data(), digest, hex.size()) == 0;
}

bool sealed_frame(std::span<const uint8_t> sealed) {
    return !sealed.empty() &&
           (sealed[0] == net::condenser_type_stored || sealed[0] == net::condenser_type_compressed);
}

bool read_relay_stream(Pipe& pipe, std::span<const uint8_t> payload, Totals& totals) {
    while (!payload.empty()) {
        if (payload.size() < 4)
            return true;
        const auto declared = dplay::stream_message_size(payload.data());
        if (declared == 0 || declared > payload.size())
            return true;
        dplay::DataMessage message{};
        const auto parsed = dplay::decode_stream_data(payload.data(), declared, &message);
        payload = payload.subspan(declared);
        if (parsed != dplay::ParseError::ok)
            continue;
        const std::span<const uint8_t> sealed{message.payload, message.payload_size};
        if (!sealed_frame(sealed))
            continue;
        if (!round_trip(pipe, sealed, totals, nullptr))
            return false;
    }
    return true;
}

bool read_relay_payload(Pipe& pipe, std::span<const uint8_t> payload, Totals& totals) {
    const bool stream =
        payload.size() >= 4 && (net::load_u32(payload.data()) >> 20) == net::dplay_envelope_token;
    if (stream)
        return read_relay_stream(pipe, payload, totals);
    if (payload.size() < dplay::data_ids_bytes)
        return true;
    const auto sealed = payload.subspan(dplay::data_ids_bytes);
    if (!sealed_frame(sealed))
        return true;
    return round_trip(pipe, sealed, totals, nullptr);
}

bool read_relay(Pipe& pipe, const std::filesystem::path& root) {
    std::filesystem::path found[std::size(kRelayGame)];
    if (std::filesystem::is_directory(root)) {
        for (const auto& entry : std::filesystem::recursive_directory_iterator(root)) {
            if (!entry.is_regular_file())
                continue;
            for (std::size_t i = 0; i < std::size(kRelayGame); ++i)
                if (entry.path().filename() == kRelayGame[i].file)
                    found[i] = entry.path();
        }
    }
    int present = 0;
    for (const auto& path : found)
        if (!path.empty())
            ++present;
    if (present != static_cast<int>(std::size(kRelayGame))) {
        std::printf(
            "owed: in-play transport for relay game 513a65dedcef72 (%s %s, %s %s)\n",
            kRelayGame[0].file,
            kRelayGame[0].digest,
            kRelayGame[1].file,
            kRelayGame[1].digest
        );
        return true;
    }
    Totals relay{};
    for (std::size_t i = 0; i < std::size(kRelayGame); ++i) {
        g_path = &found[i];
        std::ifstream in(found[i], std::ios::binary);
        const std::vector<uint8_t> bytes(
            std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>{}
        );
        if (static_cast<int>(bytes.size()) != kRelayGame[i].bytes ||
            !digest_matches(bytes, kRelayGame[i].digest)) {
            fail("relay stream digest does not match the pin");
            return false;
        }
        std::vector<uint8_t> blob;
        std::vector<oa::kingdoms::session::recording::Cgr1Record> records;
        if (!oa::kingdoms::session::recording::inflate_recording(bytes, blob) ||
            !oa::kingdoms::session::recording::parse_cgr1(blob, records)) {
            fail("relay stream did not open");
            return false;
        }
        for (const auto& record : records) {
            if (!read_relay_payload(pipe, record.payload, relay))
                return false;
        }
    }
    g_path = nullptr;
    OA_CHECK(relay.sealed == kRelaySealed);
    OA_CHECK(relay.stored == kRelayStored);
    OA_CHECK(relay.compressed == kRelayCompressed);
    OA_CHECK(relay.identical == kRelayIdentical);
    OA_CHECK(relay.clear_tail == kRelayClearTail);
    OA_CHECK(relay.identical + relay.clear_tail == relay.compressed);
    OA_CHECK(relay.resent == relay.sealed);
    OA_CHECK(relay.records == kRelayRecords);
    std::printf(
        "relay 513a65dedcef72 sealed %d stored %d compressed %d identical %d clear-tail %d "
        "resent %d records %d\n",
        relay.sealed,
        relay.stored,
        relay.compressed,
        relay.identical,
        relay.clear_tail,
        relay.resent,
        relay.records
    );
    return true;
}

} // namespace

int main() {
    const auto corpus = oa::test::kingdoms_corpus_directory();
    if (corpus.empty())
        oa::test::skip_test(
            "kingdoms transport corpus", "set OA_KINGDOMS_CORPUS_DIR to the recordings directory"
        );
    const auto root = corpus / "captures";
    if (!std::filesystem::is_directory(root)) {
        std::fprintf(stderr, "recordings directory has no captures folder\n");
        OA_CHECK(false);
        return oa::test::check_exit_status();
    }

    Scenario scenarios[] = {
        {kScenarios[0], false},
        {kScenarios[1], true},
        {kScenarios[2], true},
        {kScenarios[3], false},
        {kScenarios[4], false},
    };
    auto pipe = std::make_unique<Pipe>();
    Totals totals{};
    int files = 0;
    for (const auto& entry : std::filesystem::recursive_directory_iterator(root)) {
        if (!entry.is_regular_file() || entry.path().extension() != ".pcap")
            continue;
        const auto path = entry.path();
        g_path = &path;
        std::ifstream in(path, std::ios::binary);
        const std::vector<uint8_t> bytes(
            std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>{}
        );
        auto* scenario =
            find_scenario(scenarios, std::size(scenarios), path.parent_path().filename().string());
        if (!read_capture(*pipe, bytes, totals, scenario))
            return oa::test::check_exit_status();
        if (scenario != nullptr)
            ++scenario->pcaps;
        ++files;
    }
    g_path = nullptr;

    OA_CHECK(files >= static_cast<int>(std::size(scenarios) * 2));
    OA_CHECK(totals.sealed > 0);
    OA_CHECK(totals.stored > 0);
    OA_CHECK(totals.compressed > 0);
    OA_CHECK(totals.resent > 0);
    OA_CHECK(totals.records > 0);
    OA_CHECK(totals.identical == kCompressedIdentical);
    OA_CHECK(totals.clear_tail == kClearTailDifference);
    OA_CHECK(totals.identical + totals.clear_tail == totals.compressed);
    for (const auto& scenario : scenarios) {
        OA_CHECK(scenario.pcaps == 2);
        OA_CHECK(scenario.sealed > 0);
        if (scenario.four_load_records)
            OA_CHECK(scenario.load_records >= 4);
    }
    std::printf(
        "sealed %d stored %d compressed %d identical %d clear-tail %d resent %d records %d\n",
        totals.sealed,
        totals.stored,
        totals.compressed,
        totals.identical,
        totals.clear_tail,
        totals.resent,
        totals.records
    );
    std::printf("types");
    for (int type = 0; type < kTypeSlots; ++type)
        if (totals.types[type] != 0)
            std::printf(" %02x:%d", type, totals.types[type]);
    std::printf("\n");
    if (!read_relay(*pipe, corpus))
        return oa::test::check_exit_status();
    return oa::test::check_exit_status();
}
