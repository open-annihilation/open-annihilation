// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Transport parameters of a ten-seat game. The cases build that game's
// identity, limits, version words and record tables, then split synthetic
// datagrams laid out as that game sends them. With --corpus the same split
// runs on relay recordings and packet captures in OA_KINGDOMS_CORPUS_DIR
// or OA_KINGDOMS_CORPUS and skips without a recordings directory.

#include "oa/base/zstd/zstd.hpp"
#include "oa/netgame/dplay.hpp"
#include "oa/netgame/dplay/protocol.hpp"
#include "oa/netgame/frame.hpp"
#include "oa/netgame/match/session_lobby.hpp"
#include "oa/netgame/network.hpp"
#include "oa/netgame/socket_host.hpp"
#include "oa/netgame/wire_rules.hpp"
#include "oa/platform/files.hpp"
#include "oa/test/check.hpp"
#include "oa/test/game_data.hpp"
#include "oa/ui/frontend_multiplayer/lobby_net.hpp"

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

using namespace oa::netgame;
namespace mp = oa::ui::frontend_multiplayer;

namespace {

const char* current_test = "";

#define CHECK(condition)                                                                           \
    do {                                                                                           \
        if (!(condition)) {                                                                        \
            ++oa::test::failed_checks();                                                           \
            std::fprintf(stderr, "%s: %s:%d: %s\n", current_test, __FILE__, __LINE__, #condition); \
        }                                                                                          \
    } while (0)

// Lengths and phases of the ten-seat game, one slot per type byte.
// Self-sized types still store a prefix; the splitter reads the u16 at +1.
constexpr uint16_t kLengths[record_layout_count] = {
    0, 0, 9, 3, 0,  299, 31,  7,  9, 11, 35, 14, 6,  8, 22, 6, 4, 4,  5, 21, 1, 2, 2, 2,
    3, 6, 5, 9, 51, 5,   157, 10, 6, 10, 5,  17, 26, 3, 3,  5, 6, 15, 2, 0,  3, 3, 4,
};
constexpr uint8_t kPhases[record_layout_count] = {
    0, 0, 3, 3, 0, 3, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 1, 2, 3, 3,
    3, 3, 3, 3, 1, 1, 3, 3, 3, 3, 1, 3, 3, 3, 3, 3, 2, 2, 2, 0, 2, 1, 1,
};

static_assert(kLengths[0x05] == 299 && kLengths[0x1c] == 51 && kLengths[0x1e] == 157);
static_assert(kLengths[0x2c] == 3 && kLengths[0x2d] == 3 && kLengths[0x2e] == 4);
static_assert(kLengths[0x04] == 0 && kLengths[0x2b] == 0);
static_assert(kPhases[0x02] == 3 && kPhases[0x14] == 1 && kPhases[0x2c] == 2);
static_assert(kPhases[0x2d] == 1 && kPhases[0x2e] == 1 && kPhases[0x04] == 0);

constexpr uint8_t kSelfSizedFirst = 0x2c;
constexpr uint8_t kSelfSizedLast = 0x2e;
constexpr uint16_t kJoinVersionWord = 0x0011;

uint32_t g_now_ms = 0;

uint32_t milliseconds(void*) {
    return g_now_ms;
}

sock::HostClock shared_clock() {
    sock::HostClock clock;
    clock.now_ms = milliseconds;
    clock.advance = [](void*, uint32_t ms) { g_now_ms += ms; };
    return clock;
}

WireRules ten_seat_rules() {
    WireRules rules{};
    CHECK(parse_application_guid(
        "{B2820763-1BF1-11D2-949A-00104B1FAC10}", rules.application_guid.data()
    ));
    rules.session_flags = session_flag_game | session_flag_favour_latency;
    rules.max_players = wire_published_player_limit;
    rules.lobby_player_limit = wire_published_player_limit;
    rules.seat_limit = wire_seat_limit;
    rules.join_version_word = kJoinVersionWord;
    rules.join_version_mark = 0;
    rules.user_dwords_fixed = true;
    // The low word is the join version. The next byte is the size of the
    // join block. The label bytes that follow it are not a fixed constant.
    rules.user_dwords[0] =
        kJoinVersionWord | (static_cast<uint32_t>(create_player_data_bytes) << 16);
    rules.records.first_type = first_record_type;
    rules.records.last_type = kSelfSizedLast;
    rules.records.self_sized_first = kSelfSizedFirst;
    rules.records.self_sized_last = kSelfSizedLast;
    for (std::size_t type = 0; type < record_layout_count; ++type) {
        rules.records.length[type] = kLengths[type];
        rules.records.phase[type] = kPhases[type];
    }
    return rules;
}

void append_bytes(std::vector<uint8_t>& out, uint8_t type, uint16_t length) {
    const auto at = out.size();
    out.resize(at + length, 0x5a);
    out[at] = type;
    if (type >= kSelfSizedFirst)
        store_u16(out.data() + at + 1, length);
}

std::vector<uint8_t> ten_seat_frame() {
    std::vector<uint8_t> frame(frame_header_bytes);
    store_u32(frame.data(), static_cast<uint32_t>(first_broadcast_frame_sequence));
    append_bytes(frame, 0x02, 9);
    append_bytes(frame, 0x2c, 10);
    append_bytes(frame, 0x2d, 7);
    append_bytes(frame, 0x2e, 8);
    append_bytes(frame, 0x14, 1);
    append_bytes(frame, 0x05, 299);
    append_bytes(frame, 0x1c, 51);
    append_bytes(frame, 0x1e, 157);
    return frame;
}

bool split_frame(
    const uint8_t* frame,
    std::size_t size,
    const RecordLayout* layout,
    int32_t* sequence,
    int* total = nullptr,
    bool relay = false
) {
    if (size < frame_header_bytes)
        return false;
    if (sequence != nullptr)
        *sequence = static_cast<int32_t>(load_u32(frame));
    std::size_t at = frame_header_bytes;
    int records = 0;
    while (at < size) {
        uint16_t length = 0;
        const auto error = record_wire_length(frame + at, size - at, &length, layout);
        if (relay && error == WireError::invalid_type)
            break;
        if (error != WireError::ok || at + length > size)
            return false;
        at += length;
        ++records;
    }
    if (total == nullptr)
        return records > 0;
    *total += records;
    return true;
}

void rules_keep_totala_defaults() {
    current_test = "rules_keep_totala_defaults";
    const WireRules rules{};
    CHECK(rules == WireRules{});
    CHECK(rules.session_flags == session_flag_game);
    CHECK(rules.max_players == session::default_max_players);
    CHECK(rules.lobby_player_limit == wire_lobby_player_limit);
    CHECK(rules.seat_limit == wire_seat_limit);
    CHECK(rules.join_version_word == create_player_version_low);
    CHECK(rules.join_version_mark == create_player_version_high);
    CHECK(!rules.user_dwords_fixed);
    CHECK(std::memcmp(rules.application_guid.data(), application_guid, 16) == 0);
    CHECK(rules.records == totala_record_layout());
    CHECK(layout_phase(nullptr, 0x02) == record_phase_table[0x02]);
}

void ten_seat_lengths_and_phases() {
    current_test = "ten_seat_lengths_and_phases";
    const auto rules = ten_seat_rules();
    const auto* layout = &rules.records;
    CHECK(layout_phase(layout, 0x02) == 3);
    CHECK(layout_phase(layout, 0x06) == 2);
    CHECK(layout_phase(layout, 0x14) == 1);
    CHECK(layout_phase(layout, 0x2c) == 2);
    CHECK(layout_self_sized(layout, 0x2c));
    CHECK(layout_self_sized(layout, 0x2e));
    CHECK(!layout_self_sized(layout, 0x2b));
    CHECK(layout_has_type(layout, 0x2e));
    CHECK(!layout_has_type(nullptr, 0x2d));
    CHECK(layout_table_length(layout, 0x05) == 299);
    CHECK(layout_table_length(layout, 0x1e) == 157);

    uint16_t length = 0;
    const uint8_t past[] = {0x2d, 0x07, 0x00, 1, 2, 3, 4};
    CHECK(record_wire_length(past, sizeof past, &length, nullptr) == WireError::invalid_type);
    CHECK(record_wire_length(past, sizeof past, &length, layout) == WireError::ok && length == 7);
    const uint8_t zero = 0x04;
    CHECK(record_wire_length(&zero, 1, &length, layout) == WireError::zero_length_record);
    const uint8_t tiny[] = {0x2c, 0x01, 0x00};
    CHECK(record_wire_length(tiny, sizeof tiny, &length, layout) == WireError::ok && length == 1);
    CHECK(record_wire_length(tiny, 2, &length, layout) == WireError::truncated);
}

std::vector<uint8_t> as_datagram(const std::vector<uint8_t>& sealed) {
    std::vector<uint8_t> out(dplay::data_ids_bytes + sealed.size());
    const auto written = dplay::encode_datagram_data(
        0x11, dplay::all_players_id, sealed.data(), sealed.size(), out.data(), out.size()
    );
    if (written != out.size())
        out.clear();
    return out;
}

std::vector<uint8_t> as_stream(const std::vector<uint8_t>& sealed) {
    std::vector<uint8_t> out(dplay_envelope_bytes + dplay::data_ids_bytes + sealed.size());
    const auto written = dplay::encode_stream_data(
        dplay::Address{},
        0x11,
        dplay::all_players_id,
        sealed.data(),
        sealed.size(),
        out.data(),
        out.size()
    );
    if (written != out.size())
        out.clear();
    return out;
}

void synthetic_datagrams_split() {
    current_test = "synthetic_datagrams_split";
    const auto rules = ten_seat_rules();
    const auto frame = ten_seat_frame();
    const auto sealed = network::encode_frame(frame, false);
    int32_t sequence = 0;

    const auto datagram = as_datagram(sealed);
    CHECK(datagram.size() == dplay::data_ids_bytes + sealed.size());
    const auto opened = network::unwrap_frame(
        {datagram.data() + dplay::data_ids_bytes, datagram.size() - dplay::data_ids_bytes}
    );
    CHECK(opened.ok());
    CHECK(split_frame(opened.value->data(), opened.value->size(), &rules.records, &sequence));
    CHECK(sequence == first_broadcast_frame_sequence);

    const auto stream = as_stream(sealed);
    CHECK(stream.size() == dplay_envelope_bytes + dplay::data_ids_bytes + sealed.size());
    dplay::DataMessage message;
    CHECK(
        dplay::decode_stream_data(stream.data(), stream.size(), &message) == dplay::ParseError::ok
    );
    const auto streamed = network::unwrap_frame({message.payload, message.payload_size});
    CHECK(streamed.ok());
    CHECK(split_frame(streamed.value->data(), streamed.value->size(), &rules.records, &sequence));

    auto both = stream;
    both.insert(both.end(), stream.begin(), stream.end());
    CHECK(dplay::stream_message_size(both.data()) == stream.size());
    CHECK(dplay::stream_message_size(both.data() + stream.size()) == stream.size());

    std::vector<uint8_t> control(dplay_envelope_bytes + dplay::data_ids_bytes, 0);
    store_u32(control.data(), (dplay_envelope_token << 20) | static_cast<uint32_t>(control.size()));
    store_u32(control.data() + dplay_envelope_bytes, dplay_play_signature);
    CHECK(
        dplay::decode_stream_data(control.data(), control.size(), &message) ==
        dplay::ParseError::unsupported
    );
}

void unpack_uses_the_layout() {
    current_test = "unpack_uses_the_layout";
    const auto rules = ten_seat_rules();
    // 0x15 is one byte on 3.1c, so the following 0x2d ends that split.
    std::vector<uint8_t> totala(frame_header_bytes);
    store_u32(totala.data(), static_cast<uint32_t>(unicast_frame_sequence));
    totala.push_back(0x15);
    append_bytes(totala, 0x2d, 7);

    auto records = std::make_unique<PeerRecords>();
    UnpackOutcome outcome{};
    CHECK(
        unpack_frame_records(
            records.get(), totala.data(), totala.size(), 0, 7, 0, false, &outcome
        ) == WireError::ok
    );
    int count = 0;
    const uint8_t* data = nullptr;
    uint16_t length = 0;
    while (pop_due_record(records.get(), 0, &data, &length))
        ++count;
    CHECK(count == 1);

    peer_records_reset(records.get());
    records->record_layout = &rules.records;
    // 0x14 is one byte for the ten-seat game, then a self-sized 0x2d.
    std::vector<uint8_t> frame(frame_header_bytes);
    store_u32(frame.data(), static_cast<uint32_t>(unicast_frame_sequence));
    frame.push_back(0x14);
    append_bytes(frame, 0x2d, 7);
    CHECK(
        unpack_frame_records(records.get(), frame.data(), frame.size(), 0, 7, 0, false, &outcome) ==
        WireError::ok
    );
    count = 0;
    uint16_t second = 0;
    while (pop_due_record(records.get(), 0, &data, &length)) {
        if (count == 1)
            second = length;
        ++count;
    }
    CHECK(count == 2 && second == 7);

    // A self-sized record that ends the frame reads the length an earlier
    // frame left in the two spare bytes.
    auto spare = std::make_unique<PeerRecords>();
    spare->record_layout = &rules.records;
    std::vector<uint8_t> planted(frame_header_bytes + 3);
    store_u32(planted.data(), 0);
    planted[frame_header_bytes] = 0x00;
    planted[frame_header_bytes + 1] = 0x01;
    planted[frame_header_bytes + 2] = 0x00;
    CHECK(
        unpack_frame_records(
            spare.get(), planted.data(), planted.size(), 0, 7, 0, false, &outcome
        ) == WireError::ok
    );
    std::vector<uint8_t> tail(frame_header_bytes + 1);
    store_u32(tail.data(), 0);
    tail[frame_header_bytes] = 0x2e;
    CHECK(
        unpack_frame_records(spare.get(), tail.data(), tail.size(), 0, 7, 0, false, &outcome) ==
        WireError::ok
    );
    CHECK(pop_due_record(spare.get(), 0, &data, &length));
    CHECK(length == 1 && data[0] == 0x2e);
    CHECK(!pop_due_record(spare.get(), 0, &data, &length));
}

struct Hosted {
    match::NetConnection connection{};
    mp::LobbyNet net{};

    Hosted() = default;
    Hosted(const Hosted&) = delete;
    Hosted& operator=(const Hosted&) = delete;

    ~Hosted() { match::net_connection_destroy(&connection); }
};

bool open_host(Hosted& hosted) {
    match::SessionLobbyConfig config{};
    const uint8_t loopback[4] = {127, 0, 0, 1};
    std::memcpy(config.host.bind_ip, loopback, 4);
    std::memcpy(config.host.enum_target, loopback, 4);
    config.host.stream_port_first = config.host.datagram_port_first = config.host.enum_port = 0;
    config.host.seed = 0x51;
    config.host.clock = shared_clock();
    if (!match::net_connection_create(&hosted.connection, config))
        return false;
    hosted.net = match::session_lobby_net(&hosted.connection);
    mp::Provider provider{};
    provider.kind = mp::ProviderKind::tcpip;
    return hosted.net.open(hosted.net.context, &provider, "127.0.0.1");
}

void session_publishes_totala() {
    current_test = "session_publishes_totala";
    Hosted hosted;
    CHECK(open_host(hosted));
    uint8_t user[16]{};
    store_u32(user, 0x0e010400);
    store_u32(user + 4, 0xd);
    store_u32(user + 8, 0x000a000a);
    store_u32(user + 12, 0x016701f4);
    mp::HostRequest request{};
    request.game_name = "Totala Game";
    request.nickname = "hoster";
    request.password = "";
    request.max_players = 4;
    request.user = user;
    uint32_t local = 0;
    CHECK(hosted.net.host(hosted.net.context, &request, &local) == mp::LobbyResult::ok);
    const auto& desc = hosted.connection.session.desc;
    CHECK(desc.flags == session_flag_game);
    CHECK(desc.max_players == 4);
    CHECK(std::memcmp(desc.application_guid, application_guid, 16) == 0);
    CHECK(desc.user[0] == 0x0e010400 && desc.user[3] == 0x016701f4);
    uint8_t later[16]{};
    store_u32(later, 0x22222222);
    hosted.net.describe(
        hosted.net.context, "Totala Game", later, session_flag_game | session_flag_join_disabled, 4
    );
    CHECK(desc.flags == (session_flag_game | session_flag_join_disabled));
    CHECK(desc.user[0] == 0x22222222);
}

void session_name_limits() {
    current_test = "session_name_limits";
    auto engine = std::make_unique<dplay::Engine>();
    const std::string name = "7 Capture 4 Host 15 abnar's terrace";
    const auto host = [&](dplay::EngineConfig config, const std::string& title) {
        dplay::engine_init(engine.get(), config, {});
        CHECK(dplay::engine_host(engine.get(), {}, title.c_str(), "", 0) == dplay::result::ok);
        return std::string(engine->session_name);
    };
    CHECK(host({}, name) == name.substr(0, 32));
    dplay::EngineConfig config{};
    config.session_name_limit = 179;
    CHECK(host(config, name) == name);
    const std::string full(179, 'x');
    CHECK(host(config, full) == full);
    CHECK(host(config, full + "!") == full);
    config.session_name_limit = 180;
    CHECK(host(config, full + "!") == full);
}

void session_publishes_ten_seat() {
    current_test = "session_publishes_ten_seat";
    Hosted hosted;
    const auto rules = ten_seat_rules();
    CHECK(match::net_connection_create(&hosted.connection, [] {
        match::SessionLobbyConfig config{};
        const uint8_t loopback[4] = {127, 0, 0, 1};
        std::memcpy(config.host.bind_ip, loopback, 4);
        std::memcpy(config.host.enum_target, loopback, 4);
        config.host.stream_port_first = config.host.datagram_port_first = config.host.enum_port = 0;
        config.host.seed = 0x77;
        config.host.clock = shared_clock();
        return config;
    }()));
    match::net_connection_set_rules(&hosted.connection, rules);
    hosted.net = match::session_lobby_net(&hosted.connection);
    mp::Provider provider{};
    provider.kind = mp::ProviderKind::tcpip;
    CHECK(hosted.net.open(hosted.net.context, &provider, "127.0.0.1"));
    uint8_t user[16]{};
    store_u32(user, 0x11111111);
    mp::HostRequest request{};
    request.game_name = "Ten Seat";
    request.nickname = "hoster";
    request.password = "";
    request.max_players = 0;
    request.user = user;
    uint32_t local = 0;
    CHECK(hosted.net.host(hosted.net.context, &request, &local) == mp::LobbyResult::ok);
    const auto& session = hosted.connection.session;
    CHECK(session.desc.flags == (session_flag_game | session_flag_favour_latency));
    CHECK(session.desc.max_players == wire_published_player_limit);
    CHECK(session.seat_limit == wire_seat_limit);
    CHECK(std::memcmp(session.desc.application_guid, rules.application_guid.data(), 16) == 0);
    CHECK(session.desc.user[0] == rules.user_dwords[0]);
    CHECK(session.desc.user[0] != 0x11111111);
    CHECK(hosted.connection.packets->receiver.record_layout == &hosted.connection.rules.records);
    auto* peer = frame_receiver_find_peer(&hosted.connection.packets->receiver, 7);
    CHECK(peer != nullptr && peer->records.record_layout == &hosted.connection.rules.records);

    uint8_t later[16]{};
    store_u32(later, 0x33333333);
    hosted.net.describe(
        hosted.net.context, "Ten Seat", later, session_flag_game | session_flag_join_disabled, 16
    );
    CHECK(
        session.desc.flags ==
        (session_flag_game | session_flag_favour_latency | session_flag_join_disabled)
    );
    CHECK(session.desc.user[0] == rules.user_dwords[0]);

    CreatePlayerData block{};
    block.version_low = kJoinVersionWord;
    block.version_high = 0;
    uint8_t encoded[create_player_data_bytes]{};
    CHECK(encode_create_player_data(block, encoded, sizeof encoded) == WireError::ok);
    CHECK(
        check_create_player_data(encoded, sizeof encoded, false, nullptr, kJoinVersionWord, 0) ==
        JoinVerdict::accepted
    );
    CHECK(
        check_create_player_data(encoded, sizeof encoded, false, nullptr) ==
        JoinVerdict::version_mismatch
    );
}

// One captured relay file: a CGR1 blob of timed payloads.
struct CaptureRecord {
    uint32_t delta{};
    uint8_t direction{};
    std::vector<uint8_t> payload;
};

bool parse_cgr1(const uint8_t* blob, std::size_t size, std::vector<CaptureRecord>& out) {
    if (blob == nullptr || size < 28 || std::memcmp(blob, "CGR1", 4) != 0)
        return false;
    if (load_u16(blob + 4) != 1)
        return false;
    const auto game_len = load_u16(blob + 8);
    const auto player_len = load_u16(blob + 10);
    std::size_t at = 28;
    if (at + game_len + player_len > size)
        return false;
    at += static_cast<std::size_t>(game_len) + player_len;
    at += (4 - (at % 4)) % 4;
    out.clear();
    while (at < size) {
        if (size - at < 8)
            return false;
        CaptureRecord record;
        record.delta = load_u32(blob + at);
        record.direction = blob[at + 4];
        const auto plen = load_u16(blob + at + 6);
        at += 8;
        if (size - at < plen)
            return false;
        record.payload.assign(blob + at, blob + at + plen);
        at += plen;
        out.push_back(std::move(record));
    }
    return true;
}

// The most a captured recording may expand to. A frame that names more is refused.
constexpr std::size_t kCorpusExpandLimit = 64u * 1024u * 1024u;

bool inflate_zstd(const std::vector<uint8_t>& frame, std::vector<uint8_t>& out) {
    const auto named = oa::base::zstd::content_size(frame, kCorpusExpandLimit);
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
            out.size() >= kCorpusExpandLimit)
            return false;
        const auto grown = out.size() * 2;
        out.resize(grown > kCorpusExpandLimit ? kCorpusExpandLimit : grown);
    }
}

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

using Bytes = std::span<const uint8_t>;

enum class Framing { relay, datagram, stream };

bool count_frame_records(
    Bytes frame, const RecordLayout* layout, CaptureCounts& counts, Framing framing
) {
    const auto opened = network::unwrap_frame(frame);
    // Relay logs may include unrelated traffic and incomplete tails.
    if (!opened.ok())
        return framing == Framing::relay;
    const auto& bytes = *opened.value;
    return split_frame(
        bytes.data(), bytes.size(), layout, nullptr, &counts.records, framing == Framing::relay
    );
}

bool split_payload(
    Bytes payload, const RecordLayout* layout, CaptureCounts& counts, Framing framing
) {
    const bool stream =
        framing == Framing::stream || (framing == Framing::relay && payload.size() >= 4 &&
                                       (load_u32(payload.data()) >> 20) == dplay_envelope_token);
    if (!stream) {
        if (payload.size() < dplay::data_ids_bytes)
            return framing == Framing::relay;
        return count_frame_records(payload.subspan(dplay::data_ids_bytes), layout, counts, framing);
    }
    while (!payload.empty()) {
        if (payload.size() < 4)
            return framing == Framing::relay;
        const auto declared = dplay::stream_message_size(payload.data());
        if (declared == 0 || declared > payload.size())
            return framing == Framing::relay;
        dplay::DataMessage message;
        const auto parsed = dplay::decode_stream_data(payload.data(), declared, &message);
        payload = payload.subspan(declared);
        if (parsed == dplay::ParseError::unsupported) {
            ++counts.control;
            continue;
        }
        if (parsed != dplay::ParseError::ok && framing == Framing::relay)
            continue;
        if (parsed != dplay::ParseError::ok ||
            !count_frame_records({message.payload, message.payload_size}, layout, counts, framing))
            return false;
        ++counts.streams;
    }
    return true;
}

void synthetic_capture_splits() {
    current_test = "synthetic_capture_splits";
    const auto rules = ten_seat_rules();
    const auto frame = ten_seat_frame();
    const auto sealed = network::encode_frame(frame, false);
    const auto datagram = as_datagram(sealed);
    CHECK(!datagram.empty());

    const char* game = "game";
    const char* player = "player";
    const auto game_len = static_cast<uint16_t>(std::strlen(game));
    const auto player_len = static_cast<uint16_t>(std::strlen(player));
    std::vector<uint8_t> blob(28 + game_len + player_len);
    std::memcpy(blob.data(), "CGR1", 4);
    store_u16(blob.data() + 4, 1);
    store_u16(blob.data() + 8, game_len);
    store_u16(blob.data() + 10, player_len);
    std::memcpy(blob.data() + 28, game, game_len);
    std::memcpy(blob.data() + 28 + game_len, player, player_len);
    auto at = static_cast<std::size_t>(28 + game_len + player_len);
    const auto pad = (4 - (at % 4)) % 4;
    blob.resize(blob.size() + pad + 8 + datagram.size());
    at += pad;
    store_u32(blob.data() + at, 5);
    blob[at + 4] = 1;
    store_u16(blob.data() + at + 6, static_cast<uint16_t>(datagram.size()));
    std::memcpy(blob.data() + at + 8, datagram.data(), datagram.size());

    std::vector<CaptureRecord> records;
    CHECK(parse_cgr1(blob.data(), blob.size(), records));
    CHECK(records.size() == 1 && records[0].delta == 5 && records[0].direction == 1);
    CaptureCounts counts;
    CHECK(
        records.size() == 1 &&
        split_payload(records[0].payload, &rules.records, counts, Framing::relay)
    );
    CHECK(counts.records == 8);
    CHECK(split_payload(as_stream(sealed), &rules.records, counts, Framing::relay));
    CHECK(counts.records == 16);
    CHECK(!parse_cgr1(blob.data(), 4, records));
}

uint16_t network_word(Bytes bytes, std::size_t at) {
    return static_cast<uint16_t>((bytes[at] << 8) | bytes[at + 1]);
}

// Ethernet and IPv4. The captures carry whole DirectPlay messages in TCP
// segments. A partial message must not count as a successful decode.
void read_packet(Bytes packet, const RecordLayout* layout, CaptureCounts& counts) {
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
        if (split_payload(data.subspan(8, size - 8), layout, counts, Framing::datagram))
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
    if (!split_payload(data.subspan(start), layout, counts, Framing::stream))
        ++counts.rejected;
}

// Classic little-endian Ethernet PCAP. Only the captured length advances
// the cursor, even when the recorder saved just the start of a packet.
constexpr uint32_t kPcapMagic = 0xa1b2c3d4;

bool read_pcap(Bytes bytes, const RecordLayout* layout, CaptureCounts& counts) {
    constexpr std::size_t file_header = 24;
    constexpr std::size_t packet_header = 16;
    if (bytes.size() < file_header || load_u32(bytes.data()) != kPcapMagic ||
        load_u16(bytes.data() + 4) != 2 || load_u16(bytes.data() + 6) != 4 ||
        load_u32(bytes.data() + 20) != 1)
        return false;
    bytes = bytes.subspan(file_header);
    while (!bytes.empty()) {
        if (bytes.size() < packet_header)
            return false;
        const auto saved = load_u32(bytes.data() + 8);
        const auto original = load_u32(bytes.data() + 12);
        bytes = bytes.subspan(packet_header);
        if (saved > bytes.size() || saved > original)
            return false;
        if (saved < original)
            ++counts.truncated;
        else
            read_packet(bytes.first(saved), layout, counts);
        bytes = bytes.subspan(saved);
    }
    return true;
}

void synthetic_pcap() {
    current_test = "synthetic_pcap";
    const auto rules = ten_seat_rules();
    const auto sealed = network::encode_frame(ten_seat_frame(), false);
    const auto datagram = as_datagram(sealed);
    std::vector<uint8_t> capture(24);
    store_u32(capture.data(), 0xa1b2c3d4);
    store_u16(capture.data() + 4, 2);
    store_u16(capture.data() + 6, 4);
    store_u32(capture.data() + 16, 65535);
    store_u32(capture.data() + 20, 1);
    const auto append = [&](uint8_t protocol, uint16_t destination, Bytes payload, bool truncate) {
        const auto header = protocol == 6 ? 20u : 8u;
        const auto size = static_cast<uint32_t>(14 + 20 + header + payload.size());
        const auto at = capture.size();
        capture.resize(at + 16 + size);
        auto* record = capture.data() + at;
        store_u32(record + 8, truncate ? size - 1 : size);
        store_u32(record + 12, size);
        auto* ip = record + 16 + 14;
        ip[-2] = 8;
        ip[0] = 0x45;
        ip[2] = static_cast<uint8_t>((size - 14) >> 8);
        ip[3] = static_cast<uint8_t>(size - 14);
        ip[9] = protocol;
        auto* data = ip + 20;
        data[2] = static_cast<uint8_t>(destination >> 8);
        data[3] = static_cast<uint8_t>(destination);
        if (protocol == 6)
            data[12] = 0x50;
        else {
            data[4] = static_cast<uint8_t>((size - 34) >> 8);
            data[5] = static_cast<uint8_t>(size - 34);
        }
        std::memcpy(data + header, payload.data(), payload.size());
        if (truncate)
            capture.pop_back();
    };
    append(17, 2350, datagram, false);
    append(17, 2350, datagram, true);
    append(1, 2350, datagram, false);
    append(17, 1900, datagram, false);
    append(6, 2300, as_stream(sealed), false);
    append(17, 2400, datagram, false);
    CaptureCounts counts;
    CHECK(read_pcap(capture, &rules.records, counts));
    CHECK(counts.datagrams == 2 && counts.streams == 1 && counts.records == 24);
    CHECK(counts.truncated == 1 && counts.other_packets == 1 && counts.other_udp == 1);
    CHECK(counts.rejected == 0);
    auto damaged = datagram;
    damaged.at(9) ^= 1;
    append(17, 2350, damaged, false);
    CaptureCounts bad;
    CHECK(read_pcap(capture, &rules.records, bad));
    CHECK(bad.rejected == 1 && bad.datagrams == 2 && bad.records == 24);
    capture.pop_back();
    CHECK(!read_pcap(capture, &rules.records, counts));
}

int run_corpus() {
    current_test = "corpus";
    constexpr auto what = "kingdoms transport corpus";
    auto dir = oa::test::kingdoms_corpus_directory();
    if (dir.empty())
        dir = oa::test::directory_from_environment("OA_KINGDOMS_CORPUS");
    if (dir.empty())
        oa::test::skip_test(
            what, "set OA_KINGDOMS_CORPUS_DIR or OA_KINGDOMS_CORPUS to a recordings directory"
        );
    const auto rules = ten_seat_rules();
    int files = 0;
    int captures = 0;
    int relay_records = 0;
    for (const auto& entry : std::filesystem::recursive_directory_iterator(dir)) {
        if (!entry.is_regular_file())
            continue;
        ++files;
        std::ifstream in(entry.path(), std::ios::binary);
        std::vector<uint8_t> bytes(std::istreambuf_iterator<char>(in), {});
        if (bytes.size() >= 4 && bytes[0] == 0x28 && bytes[1] == 0xb5 && bytes[2] == 0x2f &&
            bytes[3] == 0xfd) {
            std::vector<uint8_t> inflated;
            if (!inflate_zstd(bytes, inflated))
                return 1;
            bytes = std::move(inflated);
        }
        CaptureCounts counts;
        if (entry.path().extension() == ".pcap" ||
            (bytes.size() >= 4 && load_u32(bytes.data()) == kPcapMagic)) {
            const bool complete = read_pcap(bytes, &rules.records, counts);
            std::printf(
                "%s: %d UDP datagrams and %d TCP messages decoded (%d records), "
                "%d rejected, %d truncated, %d other UDP, %d session control, "
                "%d other packets (non-data TCP or other protocols)\n",
                oa::platform::path_to_utf8(entry.path()).c_str(),
                counts.datagrams,
                counts.streams,
                counts.records,
                counts.rejected,
                counts.truncated,
                counts.other_udp,
                counts.control,
                counts.other_packets
            );
            CHECK(complete);
            CHECK(counts.records > 0);
            CHECK(counts.rejected == 0);
            ++captures;
            continue;
        }
        std::vector<CaptureRecord> captured;
        if (!parse_cgr1(bytes.data(), bytes.size(), captured))
            continue;
        for (const auto& record : captured) {
            if (!split_payload(record.payload, &rules.records, counts, Framing::relay)) {
                std::fprintf(
                    stderr,
                    "invalid relay payload in %s\n",
                    oa::platform::path_to_utf8(entry.path()).c_str()
                );
                return 1;
            }
        }
        relay_records += counts.records;
    }
    if (files == 0)
        oa::test::skip_test(what, "the recordings directory is empty");
    if (captures == 0 && relay_records == 0) {
        std::fprintf(stderr, "corpus has no decodable recording\n");
        return 1;
    }
    return oa::test::check_exit_status();
}

} // namespace

int main(int argc, char** argv) {
    if (argc > 1 && std::strcmp(argv[1], "--corpus") == 0)
        return run_corpus();
    rules_keep_totala_defaults();
    ten_seat_lengths_and_phases();
    synthetic_datagrams_split();
    unpack_uses_the_layout();
    synthetic_capture_splits();
    synthetic_pcap();
    session_publishes_totala();
    session_publishes_ten_seat();
    session_name_limits();
    return oa::test::check_exit_status();
}
