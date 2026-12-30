// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A hosted Kingdoms session answers a recorded enumeration and presents the
// recorded join block, and a joiner plays with the recorded host when that
// host names its router. Expected bytes are the recording's own messages.

#include "oa/kingdoms/netgame/session.hpp"

#include "oa/base/bytes.hpp"
#include "oa/kingdoms/netgame/transport/receive.hpp"
#include "oa/netgame/transport/dplay/engine.hpp"
#include "oa/netgame/transport/dplay/protocol.hpp"
#include "oa/netgame/transport/session.hpp"
#include "oa/test/check.hpp"
#include "oa/test/game_data.hpp"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

namespace identity = oa::kingdoms::netgame::session;
namespace play = oa::netgame::dplay;
namespace shared = oa::netgame::session;

using oa::base::bytes::load_le16;
using oa::base::bytes::load_le32;
using oa::base::bytes::store_le32;

struct Recording {
    std::vector<uint8_t> enumeration_request;
    std::vector<uint8_t> enumeration_reply;
    std::vector<uint8_t> create_player;
    std::vector<uint8_t> system_id_reply; ///< the id the host gave the joining machine
    std::vector<uint8_t> player_id_reply; ///< the id it gave that machine's player
    std::vector<uint8_t> roster;          ///< its answer to the machine's admission
};

void keep_first(std::vector<uint8_t>& slot, const uint8_t* bytes, std::size_t size) {
    if (!slot.empty())
        return;
    slot.assign(bytes, bytes + size);
}

void take_message(std::span<const uint8_t> payload, Recording& found) {
    for (std::size_t i = 0; i + play::header_bytes <= payload.size(); ++i) {
        const auto word = load_le32(payload.data() + i);
        if ((word >> 20) != oa::netgame::dplay_envelope_token)
            continue;
        const auto size = static_cast<std::size_t>(word & oa::netgame::dplay_envelope_size_mask);
        if (size < play::header_bytes || i + size > payload.size())
            continue;
        if (load_le32(payload.data() + i + oa::netgame::dplay_envelope_bytes) !=
            oa::netgame::dplay_play_signature)
            continue;
        const auto command = load_le16(payload.data() + i + oa::netgame::dplay_envelope_bytes + 4);
        const auto* start = payload.data() + i;
        if (command == play::command::enum_sessions)
            keep_first(found.enumeration_request, start, size);
        else if (command == play::command::enum_sessions_reply)
            keep_first(found.enumeration_reply, start, size);
        else if (command == play::command::create_player)
            keep_first(found.create_player, start, size);
        else if (command == play::command::request_player_reply)
            keep_first(
                found.system_id_reply.empty() ? found.system_id_reply : found.player_id_reply,
                start,
                size
            );
        else if (command == play::command::super_enum_players_reply)
            keep_first(found.roster, start, size);
    }
}

void read_packet(std::span<const uint8_t> packet, Recording& found) {
    if (packet.size() < 14 || load_le16(packet.data() + 12) != 0x0008)
        return;
    const auto* ip = packet.data() + 14;
    const auto ip_bytes = packet.size() - 14;
    if (ip_bytes < 20 || (ip[0] >> 4) != 4)
        return;
    const auto header = static_cast<std::size_t>(ip[0] & 0x0f) * 4;
    if (header < 20 || header > ip_bytes)
        return;
    const auto protocol = ip[9];
    const auto rest = ip_bytes - header;
    std::size_t payload_at = 0;
    if (protocol == 17) {
        if (rest < 8)
            return;
        payload_at = 8;
    } else if (protocol == 6) {
        if (rest < 20)
            return;
        payload_at = static_cast<std::size_t>(ip[header + 12] >> 4) * 4;
        if (payload_at < 20 || payload_at > rest)
            return;
    } else {
        return;
    }
    take_message(std::span<const uint8_t>(ip + header + payload_at, rest - payload_at), found);
}

bool read_pcap(std::span<const uint8_t> bytes, Recording& found) {
    constexpr std::size_t file_header = 24;
    constexpr std::size_t packet_header = 16;
    if (bytes.size() < file_header || load_le32(bytes.data()) != 0xa1b2c3d4 ||
        load_le16(bytes.data() + 4) != 2 || load_le16(bytes.data() + 6) != 4 ||
        load_le32(bytes.data() + 20) != 1)
        return false;
    bytes = bytes.subspan(file_header);
    while (!bytes.empty()) {
        if (bytes.size() < packet_header)
            return false;
        const auto saved = load_le32(bytes.data() + 8);
        const auto original = load_le32(bytes.data() + 12);
        bytes = bytes.subspan(packet_header);
        if (saved > bytes.size() || saved > original)
            return false;
        if (saved == original)
            read_packet(bytes.first(saved), found);
        bytes = bytes.subspan(saved);
    }
    return !found.enumeration_request.empty() && !found.enumeration_reply.empty() &&
           !found.create_player.empty() && !found.system_id_reply.empty() &&
           !found.player_id_reply.empty() && !found.roster.empty();
}

bool load_file(const std::filesystem::path& path, std::vector<uint8_t>& out) {
    std::ifstream in(path, std::ios::binary);
    if (!in)
        return false;
    in.seekg(0, std::ios::end);
    const auto size = in.tellg();
    if (size < 0)
        return false;
    in.seekg(0);
    out.resize(static_cast<std::size_t>(size));
    in.read(reinterpret_cast<char*>(out.data()), size);
    return static_cast<std::streamsize>(in.gcount()) == size;
}

bool take_field(std::string_view& name, std::string& field) {
    std::size_t i = 0;
    if (name.empty() || name[0] < '0' || name[0] > '9')
        return false;
    std::size_t length = 0;
    while (i < name.size() && name[i] >= '0' && name[i] <= '9') {
        length = length * 10 + static_cast<std::size_t>(name[i] - '0');
        ++i;
    }
    if (i >= name.size() || name[i] != ' ')
        return false;
    ++i;
    if (name.size() - i < length)
        return false;
    field.assign(name.substr(i, length));
    i += length;
    if (i < name.size()) {
        if (name[i] != ' ')
            return false;
        ++i;
    }
    name.remove_prefix(i);
    return true;
}

struct Sent {
    std::vector<uint8_t> bytes;
};

bool send_stream(void* context, const play::Address&, const uint8_t* bytes, std::size_t size) {
    auto* sent = static_cast<Sent*>(context);
    sent->bytes.assign(bytes, bytes + size);
    return true;
}

bool send_datagram(void* context, const play::Address&, const uint8_t* bytes, std::size_t size) {
    return send_stream(context, {}, bytes, size);
}

void check_rules() {
    oa::netgame::WireRules rules{};
    rules.seat_limit = 1;
    rules.user_dwords_fixed = true;
    rules.join_version_mark = 1;
    OA_CHECK(identity::fill_wire_rules(rules));
    uint8_t parsed[16]{};
    OA_CHECK(oa::netgame::parse_application_guid(identity::application_guid_text, parsed));
    OA_CHECK(std::memcmp(rules.application_guid.data(), parsed, 16) == 0);
    OA_CHECK(rules.session_flags == OA_KINGDOMS_NET_DESC_FLAGS);
    OA_CHECK(rules.max_players == 8);
    OA_CHECK(rules.lobby_player_limit == 8);
    OA_CHECK(rules.seat_limit == OA_KINGDOMS_PLAYER_COUNT);
    OA_CHECK(rules.join_version_word == oa::kingdoms::netgame::transport::net_join_version_word());
    OA_CHECK(rules.join_version_mark == 0);
    OA_CHECK(!rules.user_dwords_fixed);
    OA_CHECK(identity::session_name_limit == OA_KINGDOMS_NET_SESSION_NAME_BYTES - 1);
    char tiny[1]{};
    OA_CHECK(!identity::write_session_name(tiny, sizeof tiny, "A", "B", "C"));

    // The recorded host's name: decimal lengths 7, 4 and 15, then the text.
    constexpr char recorded_name[] = "7 Capture 4 Host 15 abnar's terrace";
    char wide[OA_KINGDOMS_NET_SESSION_NAME_BYTES];
    OA_CHECK(identity::write_session_name(wide, sizeof wide, "Capture", "Host", "abnar's terrace"));
    OA_CHECK(std::strcmp(wide, recorded_name) == 0);
    const auto encoded = std::strlen(recorded_name);
    char exact[sizeof wide];
    std::memset(exact, 'Z', sizeof exact);
    OA_CHECK(
        identity::write_session_name(exact, encoded + 1, "Capture", "Host", "abnar's terrace")
    );
    OA_CHECK(std::strcmp(exact, recorded_name) == 0);
    char tight[sizeof wide];
    std::memset(tight, 'Z', sizeof tight);
    OA_CHECK(!identity::write_session_name(tight, encoded, "Capture", "Host", "abnar's terrace"));
    OA_CHECK(tight[encoded] == 'Z');
    char blocked[8];
    std::memset(blocked, 'Q', sizeof blocked);
    OA_CHECK(!identity::write_session_name(blocked, 0, "Capture", "Host", "abnar's terrace"));
    OA_CHECK(blocked[0] == 'Q');
    OA_CHECK(!identity::write_session_name(nullptr, 4, "Capture", "Host", "abnar's terrace"));
}

void check_publish() {
    // Sixteen rule bytes from the recorded host, planted at the version field.
    // The bytes before that field are different, so a copy that starts early
    // cannot return these words.
    constexpr uint8_t recorded[16] = {
        0x11,
        0x00,
        0x15,
        0x34,
        0x2e,
        0x30,
        0x42,
        0x42,
        0x00,
        0x00,
        0x00,
        0x96,
        0x00,
        0x01,
        0x6f,
        0x08,
    };
    oa::kingdoms::KingdomsPlayerInfo info{};
    std::memset(&info, 0xa5, sizeof info);
    const auto version_at = offsetof(oa::kingdoms::KingdomsPlayerInfo, version);
    std::memcpy(reinterpret_cast<uint8_t*>(&info) + version_at, recorded, sizeof recorded);
    uint32_t words[4]{};
    identity::user_words(info, words);
    for (int i = 0; i < 4; ++i)
        OA_CHECK(words[i] == load_le32(recorded + static_cast<std::size_t>(i) * 4));

    auto engine = std::make_unique<play::Engine>();
    play::EngineConfig config{};
    play::EngineIo io{};
    io.context = engine.get();
    io.send_stream = [](void*, const play::Address&, const uint8_t*, std::size_t) { return true; };
    io.send_datagram = [](void*, const play::Address&, const uint8_t*, std::size_t) {
        return true;
    };
    play::engine_init(engine.get(), config, io);
    shared::Session session{};
    shared::Backend backend{};
    backend.engine = engine.get();
    backend.now_ms = [](void*) { return 0u; };
    backend.pump = [](void*, uint32_t) {};
    backend.listen_enumeration = [](void*) { return true; };
    OA_CHECK(identity::bind_identity(session, *engine, backend));
    OA_CHECK(identity::publish_advertisement(session, "Capture", "Host", "abnar's terrace", info));
    OA_CHECK(std::strcmp(engine->session_name, "7 Capture 4 Host 15 abnar's terrace") == 0);
    for (int i = 0; i < 4; ++i)
        OA_CHECK(engine->desc.user[i] == words[i]);

    // The host chooses another map: the same game is listed under it, with its new words.
    const auto instance = engine->desc;
    info.version ^= 0x0101;
    identity::user_words(info, words);
    OA_CHECK(identity::update_advertisement(session, "Capture", "Host", "two castles", info));
    OA_CHECK(std::strcmp(engine->session_name, "7 Capture 4 Host 11 two castles") == 0);
    for (int i = 0; i < 4; ++i)
        OA_CHECK(engine->desc.user[i] == words[i]);
    OA_CHECK(std::ranges::equal(engine->desc.instance_guid, instance.instance_guid));
    OA_CHECK(engine->desc.max_players == instance.max_players);

    // A name of twelve letters is listed whole, and one of sixteen in the fifteen the
    // original game's list has a field for.
    OA_CHECK(
        identity::update_advertisement(session, "Capture", "Twelve-chars", "two castles", info)
    );
    OA_CHECK(std::strcmp(engine->session_name, "7 Capture 12 Twelve-chars 11 two castles") == 0);
    OA_CHECK(
        identity::update_advertisement(session, "Capture", "Sixteen--letters", "two castles", info)
    );
    OA_CHECK(std::strcmp(engine->session_name, "7 Capture 15 Sixteen--letter 11 two castles") == 0);

    // The short name holds the whole of either name after its mark.
    OA_CHECK(identity::engine_short_name("Twelve-chars") == "OA:Twelve-chars");
    OA_CHECK(identity::engine_short_name("Sixteen--letters") == "OA:Sixteen--letters");

    // A session that hosts nothing has no listing to change.
    auto idle = std::make_unique<play::Engine>();
    play::engine_init(idle.get(), config, io);
    backend.engine = idle.get();
    shared::Session none{};
    OA_CHECK(identity::bind_identity(none, *idle, backend));
    OA_CHECK(!identity::update_advertisement(none, "Capture", "Host", "two castles", info));
}

void check_recording(const std::filesystem::path& corpus) {
    const auto path = corpus / "captures" / "2026-12-12-two-client-tcp" / "host.pcap";
    std::vector<uint8_t> file;
    OA_CHECK(load_file(path, file));
    Recording found;
    OA_CHECK(read_pcap(file, found));
    if (oa::test::failed_checks() != 0)
        return;

    auto reply = std::make_unique<play::Message>();
    auto created = std::make_unique<play::Message>();
    OA_CHECK(
        play::decode_message(
            found.enumeration_reply.data(), found.enumeration_reply.size(), reply.get()
        ) == play::ParseError::ok
    );
    OA_CHECK(
        play::decode_message(
            found.create_player.data(), found.create_player.size(), created.get()
        ) == play::ParseError::ok
    );
    if (oa::test::failed_checks() != 0)
        return;

    std::string_view recorded_name = reply->session_name;
    std::string game;
    std::string host;
    std::string map;
    OA_CHECK(take_field(recorded_name, game));
    OA_CHECK(take_field(recorded_name, host));
    OA_CHECK(take_field(recorded_name, map));
    OA_CHECK(recorded_name.empty());
    char name[OA_KINGDOMS_NET_SESSION_NAME_BYTES];
    OA_CHECK(identity::write_session_name(name, sizeof name, game, host, map));
    OA_CHECK(std::strcmp(name, reply->session_name) == 0);

    oa::kingdoms::KingdomsPlayerInfo info{};
    uint8_t words[16]{};
    for (int i = 0; i < 4; ++i)
        store_le32(words + static_cast<std::size_t>(i) * 4, reply->desc.user[i]);
    const auto version_at = offsetof(oa::kingdoms::KingdomsPlayerInfo, version);
    std::memcpy(reinterpret_cast<uint8_t*>(&info) + version_at, words, sizeof words);
    uint32_t published[4]{};
    identity::user_words(info, published);
    for (int i = 0; i < 4; ++i)
        OA_CHECK(published[i] == reply->desc.user[i]);

    auto engine = std::make_unique<play::Engine>();
    Sent sent;
    play::EngineConfig config{};
    config.stream = reply->reply_to;
    play::EngineIo io{};
    io.context = &sent;
    io.send_stream = send_stream;
    io.send_datagram = send_datagram;
    play::engine_init(engine.get(), config, io);

    shared::Session session{};
    shared::Backend backend{};
    backend.engine = engine.get();
    backend.now_ms = [](void*) { return 0u; };
    backend.pump = [](void*, uint32_t) {};
    backend.listen_enumeration = [](void*) { return true; };
    OA_CHECK(identity::bind_identity(session, *engine, backend));
    OA_CHECK(session.max_players == 8);
    OA_CHECK(session.lobby_player_limit == 8);
    OA_CHECK(session.seat_limit == OA_KINGDOMS_PLAYER_COUNT);
    OA_CHECK(session.create_flags == OA_KINGDOMS_NET_DESC_FLAGS);
    OA_CHECK(session.join_version_mark == 0);
    OA_CHECK(engine->config.session_name_limit == identity::session_name_limit);

    OA_CHECK(
        shared::session_create_game(
            &session, name, "", published[0], published[1], published[2], published[3]
        )
    );
    uint32_t local_id = 0;
    OA_CHECK(
        shared::session_add_player(
            &session,
            &local_id,
            host.c_str(),
            host.c_str(),
            "",
            session.join_version_word,
            session.join_version_mark
        )
    );
    OA_CHECK(local_id != 0);
    std::memcpy(engine->desc.instance_guid, reply->desc.instance_guid, 16);
    engine->id_key = reply->desc.reserved[0];
    engine->desc.reserved[0] = reply->desc.reserved[0];

    sent.bytes.clear();
    play::engine_on_stream(
        engine.get(), {}, found.enumeration_request.data(), found.enumeration_request.size(), 0
    );
    OA_CHECK(sent.bytes.size() == found.enumeration_reply.size());
    OA_CHECK(
        sent.bytes.size() == found.enumeration_reply.size() &&
        std::memcmp(sent.bytes.data(), found.enumeration_reply.data(), sent.bytes.size()) == 0
    );

    const play::EnginePlayer* player = nullptr;
    for (const auto& slot : engine->players) {
        if (!slot.used || (slot.info.flags & play::player_flag::system_player) != 0)
            continue;
        player = &slot;
        break;
    }
    OA_CHECK(player != nullptr);
    if (player == nullptr)
        return;
    OA_CHECK(player->info.data_size == created->player.data_size);
    OA_CHECK(
        player->info.data_size == created->player.data_size &&
        std::memcmp(player->info.data, created->player.data, player->info.data_size) == 0
    );
}

/// The address the recorded host's messages came from, on the network it shared with the joiner.
constexpr play::Address host_source{{172, 31, 1, 10}, 36559};
/// Where that host listened there.
constexpr play::Address host_stream{{172, 31, 1, 10}, 2300};
constexpr play::Address host_datagram{{172, 31, 1, 10}, 2350};
/// The address and ports the same host has on its router.
constexpr play::Address router_stream{{203, 0, 113, 5}, 21193};
constexpr play::Address router_datagram{{203, 0, 113, 5}, 21194};

bool same_endpoint(const play::Address& a, const play::Address& b) {
    return std::memcmp(a.ip, b.ip, sizeof a.ip) == 0 && a.port == b.port;
}

/// Puts an endpoint in the place of every one that names a port and no address.
///
/// @param[in,out] message Recorded message.
/// @param port Port of the endpoints to replace.
/// @param endpoint Endpoint to write.
/// @return How many it replaced.
int name_endpoint(std::vector<uint8_t>& message, uint16_t port, const play::Address& endpoint) {
    const uint8_t unnamed[] = {
        2, 0, static_cast<uint8_t>(port >> 8), static_cast<uint8_t>(port), 0, 0, 0, 0
    };
    const uint8_t named[] = {
        2,
        0,
        static_cast<uint8_t>(endpoint.port >> 8),
        static_cast<uint8_t>(endpoint.port),
        endpoint.ip[0],
        endpoint.ip[1],
        endpoint.ip[2],
        endpoint.ip[3]
    };
    int replaced = 0;
    for (auto at = message.begin();;) {
        at = std::search(at, message.end(), std::begin(unnamed), std::end(unnamed));
        if (at == message.end())
            return replaced;
        at = std::copy(std::begin(named), std::end(named), at);
        ++replaced;
    }
}

/// The recorded host on the joiner's network. It hears only what reaches a
/// port it listens on, and answers with its recorded messages.
struct RecordedHost {
    play::Engine* joiner{};
    Recording recorded;
    std::vector<std::vector<uint8_t>> answers; ///< not yet delivered
    int ids_asked{};
    int streams{};
    int datagrams{};
    int lost{}; ///< messages sent where nothing listens
};

bool host_hears_stream(
    void* context, const play::Address& to, const uint8_t* bytes, std::size_t size
) {
    auto& host = *static_cast<RecordedHost*>(context);
    if (!same_endpoint(to, host_stream)) {
        ++host.lost;
        return false;
    }
    ++host.streams;
    if (size < play::header_bytes ||
        load_le32(bytes + oa::netgame::dplay_envelope_bytes) != oa::netgame::dplay_play_signature)
        return true;
    const auto command = load_le16(bytes + oa::netgame::dplay_envelope_bytes + 4);
    if (command == play::command::request_player_id)
        host.answers.push_back(
            host.ids_asked++ == 0 ? host.recorded.system_id_reply : host.recorded.player_id_reply
        );
    else if (command == play::command::add_forward_request)
        host.answers.push_back(host.recorded.roster);
    return true;
}

bool host_hears_datagram(void* context, const play::Address& to, const uint8_t*, std::size_t) {
    auto& host = *static_cast<RecordedHost*>(context);
    if (to.port == play::enum_port)
        host.answers.push_back(host.recorded.enumeration_reply);
    else if (same_endpoint(to, host_datagram))
        ++host.datagrams;
    else
        ++host.lost;
    return true;
}

void deliver_answers(void* context, uint32_t) {
    auto& host = *static_cast<RecordedHost*>(context);
    const auto answers = std::exchange(host.answers, {});
    for (const auto& answer : answers)
        play::engine_on_stream(host.joiner, host_source, answer.data(), answer.size(), 0);
}

/// An original host whose messages name its router's address and ports is
/// joined, and played with, where it listens on the joiner's own network.
void check_host_behind_the_same_router(const std::filesystem::path& corpus) {
    std::vector<uint8_t> file;
    OA_CHECK(load_file(corpus / "captures" / "2026-12-12-two-client-tcp" / "host.pcap", file));
    RecordedHost host;
    OA_CHECK(read_pcap(file, host.recorded));
    if (oa::test::failed_checks() != 0)
        return;
    // Each message names the host in its header, and the roster again in the host's entries.
    auto& recorded = host.recorded;
    OA_CHECK(name_endpoint(recorded.enumeration_reply, host_stream.port, router_stream) == 1);
    OA_CHECK(name_endpoint(recorded.system_id_reply, host_stream.port, router_stream) == 1);
    OA_CHECK(name_endpoint(recorded.player_id_reply, host_stream.port, router_stream) == 1);
    OA_CHECK(name_endpoint(recorded.roster, host_stream.port, router_stream) > 1);
    OA_CHECK(name_endpoint(recorded.roster, host_datagram.port, router_datagram) > 0);

    auto engine = std::make_unique<play::Engine>();
    host.joiner = engine.get();
    play::EngineConfig config{};
    config.stream.port = play::stream_port_first;
    config.datagram.port = play::datagram_port_first;
    play::engine_init(
        engine.get(), config, play::EngineIo{&host, host_hears_stream, host_hears_datagram}
    );
    shared::Backend backend{};
    backend.engine = engine.get();
    backend.context = &host;
    backend.pump = deliver_answers;
    shared::Session session{};
    OA_CHECK(identity::bind_identity(session, *engine, backend));

    OA_CHECK(shared::session_request_games(&session));
    shared::GameEntry games[2];
    OA_CHECK(shared::session_list_games(&session, games, 2) == 1);
    const bool joined = shared::session_join_game(&session, games[0].instance);
    OA_CHECK(joined);
    if (!joined)
        return;
    uint32_t player = 0;
    OA_CHECK(
        shared::session_add_player(
            &session, &player, "Join", "Join", "", session.join_version_word, 0
        )
    );

    // The host is still listed as it names itself, and reached where it listens.
    const auto* machine = play::engine_find_player(engine.get(), engine->name_server_id);
    OA_CHECK(machine != nullptr);
    if (machine == nullptr)
        return;
    OA_CHECK(same_endpoint(machine->info.stream, router_stream));
    OA_CHECK(same_endpoint(machine->info.datagram, router_datagram));

    const uint8_t record[] = {0x02};
    for (const bool guaranteed : {true, false}) {
        host.streams = host.datagrams = 0;
        shared::session_set_guaranteed(&session, guaranteed);
        OA_CHECK(
            shared::session_send(&session, player, play::all_players_id, record, sizeof record) ==
            play::result::ok
        );
        OA_CHECK(host.streams == (guaranteed ? 1 : 0));
        OA_CHECK(host.datagrams == (guaranteed ? 0 : 1));
    }
    OA_CHECK(host.lost == 0);
}

} // namespace

int main() {
    check_rules();
    check_publish();
    if (oa::test::failed_checks() != 0)
        return oa::test::check_exit_status();
    const auto corpus = oa::test::kingdoms_corpus_directory();
    if (corpus.empty())
        oa::test::skip_test("kingdoms session identity", "OA_KINGDOMS_CORPUS_DIR is not set");
    check_recording(corpus);
    check_host_behind_the_same_router(corpus);
    return oa::test::check_exit_status();
}
