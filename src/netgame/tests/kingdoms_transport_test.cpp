// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Transport parameters of a ten-seat game. The cases build that game's
// identity, limits, version words and record tables, then split synthetic
// datagrams laid out as that game sends them. With --corpus the same split
// runs on OA_KINGDOMS_CORPUS_DIR and skips when that directory is absent.

#include "oa/base/zstd/zstd.hpp"
#include "oa/netgame/dplay.hpp"
#include "oa/netgame/dplay/protocol.hpp"
#include "oa/netgame/frame.hpp"
#include "oa/netgame/match/session_lobby.hpp"
#include "oa/netgame/network.hpp"
#include "oa/netgame/socket_host.hpp"
#include "oa/netgame/wire_rules.hpp"
#include "oa/platform/files.hpp"
#include "oa/platform/system.hpp"
#include "oa/ui/frontend_multiplayer/lobby_net.hpp"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <vector>

using namespace oa::netgame;
namespace mp = oa::ui::frontend_multiplayer;

namespace {

int failures = 0;
const char* current_test = "";

#define CHECK(condition)                                                                           \
    do {                                                                                           \
        if (!(condition)) {                                                                        \
            ++failures;                                                                            \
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
    const uint8_t* frame, std::size_t size, const RecordLayout* layout, int32_t* sequence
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
        if (error == WireError::invalid_type)
            break;
        if (error != WireError::ok || at + length > size)
            return false;
        at += length;
        ++records;
    }
    return records > 0;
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
    CHECK(records[0].payload.size() > dplay::data_ids_bytes);
    const auto opened = network::unwrap_frame(
        {records[0].payload.data() + dplay::data_ids_bytes,
         records[0].payload.size() - dplay::data_ids_bytes}
    );
    CHECK(opened.ok());
    int32_t sequence = 0;
    CHECK(split_frame(opened.value->data(), opened.value->size(), &rules.records, &sequence));
    CHECK(sequence == first_broadcast_frame_sequence);
    CHECK(!parse_cgr1(blob.data(), 4, records));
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

bool count_frame_records(
    const uint8_t* frame, std::size_t size, const RecordLayout* layout, int& records
) {
    const auto opened = network::unwrap_frame({frame, size});
    if (!opened.ok())
        return true;
    const auto& bytes = *opened.value;
    if (bytes.size() < frame_header_bytes)
        return false;
    std::size_t at = frame_header_bytes;
    while (at < bytes.size()) {
        uint16_t length = 0;
        const auto error =
            record_wire_length(bytes.data() + at, bytes.size() - at, &length, layout);
        if (error == WireError::invalid_type)
            break;
        if (error != WireError::ok || at + length > bytes.size())
            return false;
        at += length;
        ++records;
    }
    return true;
}

bool split_payload(const std::vector<uint8_t>& payload, const RecordLayout* layout, int& records) {
    std::size_t offset = 0;
    while (offset < payload.size()) {
        const auto* bytes = payload.data() + offset;
        const auto left = payload.size() - offset;
        if (left >= 4 && (load_u32(bytes) >> 20) == dplay_envelope_token) {
            const auto declared = dplay::stream_message_size(bytes);
            if (declared == 0 || declared > left)
                break;
            dplay::DataMessage message;
            const auto parsed = dplay::decode_stream_data(bytes, declared, &message);
            offset += declared;
            if (parsed != dplay::ParseError::ok)
                continue;
            if (!count_frame_records(message.payload, message.payload_size, layout, records))
                return false;
            continue;
        }
        if (left < dplay::data_ids_bytes)
            break;
        return count_frame_records(
            bytes + dplay::data_ids_bytes, left - dplay::data_ids_bytes, layout, records
        );
    }
    return true;
}

int run_corpus() {
    current_test = "corpus";
    const auto named = oa::platform::environment_value("OA_KINGDOMS_CORPUS_DIR");
    const char* dir = named ? named->c_str() : nullptr;
    std::error_code ec;
    if (dir == nullptr || dir[0] == '\0' || !std::filesystem::is_directory(dir, ec)) {
        std::printf(
            "skipped kingdoms transport corpus: OA_KINGDOMS_CORPUS_DIR is not a directory\n"
        );
        return 77;
    }
    const auto rules = ten_seat_rules();
    int files = 0;
    int decoded = 0;
    int records = 0;
    for (const auto& entry : std::filesystem::recursive_directory_iterator(dir, ec)) {
        if (ec || !entry.is_regular_file())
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
        std::vector<CaptureRecord> captured;
        if (!parse_cgr1(bytes.data(), bytes.size(), captured))
            continue;
        ++decoded;
        for (const auto& record : captured) {
            if (!split_payload(record.payload, &rules.records, records)) {
                std::fprintf(
                    stderr,
                    "corpus overrun in %s\n",
                    oa::platform::path_to_utf8(entry.path()).c_str()
                );
                return 1;
            }
        }
    }
    if (files == 0) {
        std::printf("skipped kingdoms transport corpus: OA_KINGDOMS_CORPUS_DIR holds no file\n");
        return 77;
    }
    if (decoded == 0 || records == 0) {
        std::fprintf(stderr, "corpus has no decodable recording\n");
        return 1;
    }
    return failures == 0 ? 0 : 1;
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
    session_publishes_totala();
    session_publishes_ten_seat();
    if (failures != 0)
        std::fprintf(stderr, "%d transport checks failed\n", failures);
    return failures == 0 ? 0 : 1;
}
