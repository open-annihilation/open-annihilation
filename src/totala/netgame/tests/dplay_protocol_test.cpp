// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// DirectPlay core-protocol engine tests over an in-memory network.

#include "oa/netgame/dplay/engine.hpp"
#include "oa/netgame/dplay/protocol.hpp"
#include "oa/netgame/session.hpp"
#include "oa/netgame/network.hpp"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string_view>
#include <utility>
#include <vector>

using namespace oa::netgame;
using namespace oa::netgame::dplay;
using Bytes = std::vector<uint8_t>;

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

// ---- engine over an in-memory network ----

struct Node {
    Engine engine;
    Address source;
    bool silent{}; ///< the machine has stopped: what reaches it is dropped and it sends nothing
    /// A machine behind the same router, which this one reaches from
    /// near_source instead of source; null for none.
    const Node* near{};
    Address near_source{};
    /// Where a machine that advertises its router's address and port listens
    /// on its own network; port 0 for a machine found by its ports alone.
    Address listens_stream{};
    Address listens_datagram{};
};

bool same_endpoint(const Address& a, const Address& b) {
    return std::memcmp(a.ip, b.ip, sizeof a.ip) == 0 && a.port == b.port;
}

/// Tells whether a message to an endpoint reaches a machine.
///
/// @param node The machine.
/// @param to Endpoint the message goes to.
/// @param stream True for a stream message, false for a datagram.
/// @return True when it does.
bool reached_at(const Node& node, const Address& to, bool stream) {
    const EngineConfig& config = node.engine.config;
    const Address& advertised = stream ? config.stream : config.datagram;
    const Address& listens = stream ? node.listens_stream : node.listens_datagram;
    if (listens.port == 0)
        return advertised.port == to.port;
    return same_endpoint(listens, to) || same_endpoint(advertised, to);
}

/// Returns the address a machine's messages arrive from at another.
///
/// @param from Machine sending.
/// @param to Machine receiving.
/// @return The address.
const Address& source_toward(const Node& from, const Node* to) {
    return to == from.near ? from.near_source : from.source;
}

struct Wire {
    Node* nodes[4]{};

    struct Packet {
        Node* to = nullptr;
        Address from;
        bool stream = false;
        Bytes bytes;
        Address dest{}; ///< endpoint it was sent to
    };

    std::vector<Packet> in_flight;
    std::vector<Packet> sent; // every message ever sent, in order
};

Wire* g_wire = nullptr;

struct IoContext {
    Node* self = nullptr;
};

Node* node_for(const Address& to, bool stream) {
    for (Node* n : g_wire->nodes)
        if (n != nullptr && reached_at(*n, to, stream))
            return n;
    return nullptr;
}

bool mem_send_stream(void* context, const Address& to, const uint8_t* bytes, std::size_t size) {
    Node* self = static_cast<Node*>(context);
    Node* target = node_for(to, true);
    if (target == nullptr)
        return false;
    g_wire->in_flight.push_back(
        {target, source_toward(*self, target), true, Bytes(bytes, bytes + size), to}
    );
    g_wire->sent.push_back(g_wire->in_flight.back());
    return true;
}

bool mem_send_datagram(void* context, const Address& to, const uint8_t* bytes, std::size_t size) {
    Node* self = static_cast<Node*>(context);
    g_wire->sent.push_back({nullptr, self->source, false, Bytes(bytes, bytes + size), to});
    for (Node* n : g_wire->nodes)
        if (n != nullptr && n != self &&
            (n->engine.config.enum_port == to.port || reached_at(*n, to, false)))
            g_wire->in_flight.push_back(
                {n, source_toward(*self, n), false, Bytes(bytes, bytes + size), to}
            );
    return true;
}

// Each node's address on the in-memory network, as the socket host finds
// its local address toward a destination.
bool mem_local_address(void* context, const Address&, uint8_t ip[4]) {
    std::memcpy(ip, static_cast<Node*>(context)->source.ip, 4);
    return true;
}

void deliver_all(uint32_t now) {
    for (int guard = 0; guard < 1000 && !g_wire->in_flight.empty(); ++guard) {
        auto packet = g_wire->in_flight.front();
        g_wire->in_flight.erase(g_wire->in_flight.begin());
        if (packet.to->silent)
            continue;
        if (packet.stream)
            engine_on_stream(
                &packet.to->engine, packet.from, packet.bytes.data(), packet.bytes.size(), now
            );
        else
            engine_on_datagram(
                &packet.to->engine, packet.from, packet.bytes.data(), packet.bytes.size(), now
            );
    }
}

std::unique_ptr<Node> make_node(uint8_t last_octet, uint16_t stream_port, uint32_t seed) {
    auto n = std::make_unique<Node>();
    n->source = Address{{10, 0, 0, last_octet}, 0};
    EngineConfig config{};
    config.stream.port = stream_port;
    config.datagram.port = static_cast<uint16_t>(stream_port + 50);
    config.seed = seed;
    engine_init(&n->engine, config, EngineIo{n.get(), mem_send_stream, mem_send_datagram});
    return n;
}

std::unique_ptr<Node> make_addressed_node(uint8_t last_octet, uint16_t stream_port, uint32_t seed) {
    auto n = make_node(last_octet, stream_port, seed);
    n->engine.io.local_address = mem_local_address;
    return n;
}

/// Decodes the last sent control message with a command.
///
/// @param command Command word looked for.
/// @param[out] out The message.
/// @param[out] bytes Its bytes, when not null.
/// @return False when no such message was sent.
bool last_sent(uint16_t command, Message* out, Bytes* bytes = nullptr) {
    for (auto it = g_wire->sent.rbegin(); it != g_wire->sent.rend(); ++it)
        if (decode_message(it->bytes.data(), it->bytes.size(), out) == ParseError::ok &&
            out->command == command) {
            if (bytes != nullptr)
                *bytes = it->bytes;
            return true;
        }
    return false;
}

uint32_t pop_system_type(Engine* e) {
    uint8_t buffer[512];
    uint32_t from = 1, to = 0, size = sizeof buffer;
    if (engine_receive(e, &from, &to, buffer, &size) != result::ok || from != 0 || size < 4)
        return 0;
    return load_u32(buffer);
}

void engine_rejects_wrong_password_and_full_sessions() {
    current_test = "engine_rejects_wrong_password_and_full_sessions";
    Wire wire;
    g_wire = &wire;
    auto host = make_node(1, 2300, 7);
    auto client = make_node(2, 2301, 9);
    wire.nodes[0] = host.get();
    wire.nodes[1] = client.get();

    SessionDesc desc{};
    desc.flags = session_flag::migrate_host;
    std::memcpy(desc.application_guid, application_guid, 16);
    desc.max_players = 1;
    CHECK(engine_host(&host->engine, desc, "Game", "secret", 0) == result::ok);
    CHECK((host->engine.desc.flags & session_flag::password_required) != 0);
    uint32_t host_player = 0;
    CHECK(engine_create_player(&host->engine, "h", "h", nullptr, 0, 0, &host_player) == result::ok);

    Guid app{};
    std::memcpy(app.bytes, application_guid, 16);
    const uint8_t everywhere[4] = {255, 255, 255, 255};
    // A full, password-protected session is not advertised without the ALL flag.
    CHECK(engine_enum_sessions(&client->engine, app, everywhere, 0) == result::ok);
    deliver_all(0);
    CHECK(client->engine.session_count == 0);

    host->engine.desc.max_players = 4;
    uint8_t request[256];
    const std::size_t n = encode_enum_sessions(
        client->engine.config.stream, app, "secret", enum_flag::available, request, sizeof request
    );
    engine_on_datagram(&host->engine, client->source, request, n, 0);
    deliver_all(0);
    CHECK(client->engine.session_count == 1);
    CHECK(std::strcmp(client->engine.sessions[0].name, "Game") == 0);
    CHECK(
        client->engine.sessions[0].host.ip[3] == 1 && client->engine.sessions[0].host.port == 2300
    );

    const Guid instance = client->engine.sessions[0].instance;
    CHECK(engine_join(&client->engine, instance, "wrong", 0) == result::ok);
    deliver_all(0);
    CHECK(engine_join_status(&client->engine) == result::invalid_password);
    CHECK(client->engine.state == EngineState::idle);

    CHECK(engine_join(&client->engine, instance, "secret", 0) == result::ok);
    deliver_all(0);
    CHECK(engine_join_status(&client->engine) == result::ok);
    CHECK(client->engine.system_id != 0 && client->engine.name_server_id == host->engine.system_id);

    host->engine.desc.max_players = 1;
    uint32_t id = 0;
    CHECK(
        engine_create_player(&client->engine, "c", "c", nullptr, 0, 0, &id) == result::connecting
    );
    deliver_all(0);
    CHECK(engine_create_player_status(&client->engine, &id) == result::cant_create_player);

    host->engine.desc.max_players = 4;
    CHECK(
        engine_create_player(&client->engine, "c", "c", nullptr, 0, 0, &id) == result::connecting
    );
    deliver_all(0);
    CHECK(engine_create_player_status(&client->engine, &id) == result::ok);
    CHECK(
        pop_system_type(&host->engine) == static_cast<uint32_t>(SystemMessageType::player_created)
    );

    // Unguaranteed data with the two optional bytes before the player ids.
    uint8_t datagram[16] = {0x09, 0x2e};
    store_u32(datagram + 2, id);
    store_u32(datagram + 6, host_player);
    datagram[10] = 0x02;
    engine_on_datagram(&host->engine, client->source, datagram, 11, 0);
    uint8_t out[16];
    uint32_t from = 0, to = 0, size = sizeof out;
    CHECK(engine_receive(&host->engine, &from, &to, out, &size) == result::ok);
    CHECK(from == id && to == host_player && size == 1 && out[0] == 0x02);

    // Buffer-too-small leaves the message queued with its size.
    CHECK(engine_send(&client->engine, id, host_player, send_guaranteed, out, 1) == result::ok);
    deliver_all(0);
    size = 0;
    CHECK(
        engine_receive(&host->engine, &from, &to, out, &size) == result::buffer_too_small &&
        size == 1
    );
    size = sizeof out;
    CHECK(engine_receive(&host->engine, &from, &to, out, &size) == result::ok && size == 1);
    CHECK(engine_receive(&host->engine, &from, &to, out, &size) == result::no_messages);

    // The session has the migrate-host flag: when the host leaves, the one
    // machine left takes its place.
    engine_close(&host->engine);
    deliver_all(0);
    CHECK(
        pop_system_type(&client->engine) ==
        static_cast<uint32_t>(SystemMessageType::player_destroyed)
    );
    CHECK(
        pop_system_type(&client->engine) == static_cast<uint32_t>(SystemMessageType::host_changed)
    );
    CHECK(client->engine.state == EngineState::open_host);
    g_wire = nullptr;
}

// A joiner's AddForwardRequest ends with the session's first reserved
// dword, as the enumeration reply gave it; headers carry each sender's own
// address; SessionDescChanged ends with 80 zero bytes and fills the
// description's string fields.
void join_and_description_messages_carry_what_the_game_sends() {
    current_test = "join_and_description_messages_carry_what_the_game_sends";
    Wire wire;
    g_wire = &wire;
    auto host = make_addressed_node(1, 2300, 11);
    auto client = make_addressed_node(2, 2301, 13);
    wire.nodes[0] = host.get();
    wire.nodes[1] = client.get();

    SessionDesc desc{};
    desc.flags = session_flag::migrate_host;
    std::memcpy(desc.application_guid, application_guid, 16);
    desc.max_players = 4;
    CHECK(engine_host(&host->engine, desc, "Game", "", 0) == result::ok);
    const uint32_t key = host->engine.desc.reserved[0];
    CHECK(key == host->engine.id_key && key != 0);
    Guid app{};
    std::memcpy(app.bytes, application_guid, 16);
    const uint8_t host_ip[4] = {10, 0, 0, 1};
    CHECK(engine_enum_sessions(&client->engine, app, host_ip, 0) == result::ok);
    Message m{};
    CHECK(
        last_sent(command::enum_sessions, &m) && m.reply_to.ip[3] == 2 && m.reply_to.port == 2301
    );
    deliver_all(0);
    CHECK(client->engine.session_count == 1 && client->engine.sessions[0].desc.reserved[0] == key);
    CHECK(
        last_sent(command::enum_sessions_reply, &m) && m.reply_to.ip[3] == 1 &&
        m.reply_to.port == 2300
    );

    CHECK(
        engine_join(&client->engine, client->engine.sessions[0].instance, nullptr, 12345) ==
        result::ok
    );
    deliver_all(12345);
    CHECK(engine_join_status(&client->engine) == result::ok);
    CHECK(last_sent(command::add_forward_request, &m));
    CHECK(m.tick == key && m.reply_to.ip[3] == 2 && m.reply_to.ip[0] == 10);

    // The session description changes with its tail and string offsets.
    SessionDesc changed = host->engine.desc;
    changed.user[0] = 0x0e020400;
    CHECK(engine_set_session_desc(&host->engine, changed, "Game  Map", "") == result::ok);
    Bytes bytes;
    CHECK(last_sent(command::session_desc_changed, &m, &bytes));
    CHECK(m.desc.name_pointer == session_desc_changed_name_offset);
    CHECK(m.desc.password_pointer == session_desc_changed_password_offset("Game  Map"));
    CHECK(m.desc.password_pointer == session_desc_changed_name_offset + 2 * (9 + 1));
    CHECK(std::strcmp(m.session_name, "Game  Map") == 0 && m.desc.user[0] == 0x0e020400);
    const std::size_t body = header_bytes + 12 + session_desc_bytes + 2 * (9 + 1) + 2;
    CHECK(bytes.size() == body + session_desc_changed_tail_bytes);
    bool zero_tail = bytes.size() == body + session_desc_changed_tail_bytes;
    for (std::size_t i = body; i < bytes.size(); ++i)
        zero_tail = zero_tail && bytes[i] == 0;
    CHECK(zero_tail);
    deliver_all(0);
    CHECK(client->engine.desc.user[0] == 0x0e020400);

    // Under the session-description rule the host publishes the
    // description again with its password field 0 and no password.
    host->engine.publish_without_password = true;
    CHECK(engine_set_session_desc(&host->engine, changed, "Game  Map", "") == result::ok);
    CHECK(last_sent(command::session_desc_changed, &m, &bytes));
    CHECK(m.desc.password_pointer == 0 && m.desc.name_pointer == session_desc_changed_name_offset);
    CHECK((m.desc.flags & session_flag::password_required) == 0);
    host->engine.publish_without_password = false;
    deliver_all(0);

    // An advertised address is written as it is.
    auto fixed = make_node(3, 2302, 17);
    wire.nodes[2] = fixed.get();
    const uint8_t advertised[4] = {192, 0, 2, 7};
    std::memcpy(fixed->engine.config.stream.ip, advertised, 4);
    fixed->engine.io.local_address = mem_local_address;
    CHECK(engine_enum_sessions(&fixed->engine, app, host_ip, 0) == result::ok);
    CHECK(last_sent(command::enum_sessions, &m) && std::memcmp(m.reply_to.ip, advertised, 4) == 0);
    deliver_all(0);
    g_wire = nullptr;
}

void session_desc_changed_codec_round_trips_with_its_tail() {
    current_test = "session_desc_changed_codec_round_trips_with_its_tail";
    SessionDesc desc{};
    desc.flags = session_flag::migrate_host | session_flag::join_disabled;
    desc.max_players = 3;
    desc.current_players = 2;
    desc.name_pointer = 0x1234;
    desc.password_pointer = 0x5678;
    desc.reserved[0] = 0x11223344;
    desc.user[3] = 0x016701f4;
    uint8_t out[512];
    const Address from{{10, 66, 4, 200}, 2300};
    const std::size_t n = encode_session_desc_changed(from, 0, desc, "Name", "pw", out, sizeof out);
    const std::size_t strings = 2 * (4 + 1) + 2 * (2 + 1);
    CHECK(n == header_bytes + 12 + session_desc_bytes + strings + session_desc_changed_tail_bytes);
    Message m{};
    CHECK(decode_message(out, n, &m) == ParseError::ok);
    CHECK(std::strcmp(m.session_name, "Name") == 0 && std::strcmp(m.password, "pw") == 0);
    CHECK(
        m.desc.name_pointer == 0x1234 && m.desc.password_pointer == 0x5678 &&
        m.desc.reserved[0] == 0x11223344
    );
    CHECK(
        m.desc.flags == desc.flags && m.desc.user[3] == 0x016701f4 && m.desc.current_players == 2
    );
    CHECK(address_equal(m.reply_to, from));
    CHECK(load_u32(out + header_bytes + 4) == session_desc_changed_name_offset);
    CHECK(load_u32(out + header_bytes + 8) == session_desc_changed_password_offset("Name"));
    uint8_t short_buffer[header_bytes + 12 + session_desc_bytes + 20];
    CHECK(
        encode_session_desc_changed(
            from, 0, desc, "Name", "pw", short_buffer, sizeof short_buffer
        ) == 0
    );
}

void join_reject_reasons_follow_the_packet_pump() {
    current_test = "join_reject_reasons_follow_the_packet_pump";
    uint8_t image[system_message::create_bytes + create_player_data_bytes]{};
    store_u32(image, static_cast<uint32_t>(SystemMessageType::player_created));
    store_u32(image + system_message::create_data, system_message::create_bytes);
    store_u32(image + system_message::create_data_size, create_player_data_bytes);
    CreatePlayerData block{};
    std::memcpy(block.tag, "PASS", 4);
    block.version_high = create_player_version_high;
    CHECK(
        encode_create_player_data(
            block, image + system_message::create_bytes, create_player_data_bytes
        ) == WireError::ok
    );
    using oa::netgame::session::session_join_reject_reason;
    CHECK(session_join_reject_reason(image, sizeof image, false, true, "pass") == 0);
    CHECK(session_join_reject_reason(image, sizeof image, false, true, "other") == 4);
    CHECK(session_join_reject_reason(image, sizeof image, true, false, nullptr) == 3);
    image[system_message::create_bytes + 0x13] = 0x51;
    CHECK(session_join_reject_reason(image, sizeof image, false, false, nullptr) == 8);
}

// ---- sessions of several machines ----

constexpr uint8_t everywhere[4] = {255, 255, 255, 255};
constexpr auto created = static_cast<uint32_t>(SystemMessageType::player_created);
constexpr auto destroyed = static_cast<uint32_t>(SystemMessageType::player_destroyed);
constexpr auto became_host = static_cast<uint32_t>(SystemMessageType::host_changed);
constexpr auto lost = static_cast<uint32_t>(SystemMessageType::session_lost);
constexpr auto data_changed = static_cast<uint32_t>(SystemMessageType::player_data_changed);
constexpr auto name_changed = static_cast<uint32_t>(SystemMessageType::player_name_changed);
using Types = std::vector<uint32_t>;

Guid game_application() {
    Guid app{};
    std::memcpy(app.bytes, application_guid, 16);
    return app;
}

/// Hosts a game with one application player.
///
/// @param host Machine hosting.
/// @param flags Session flags.
/// @param[out] player The player's id.
/// @return True when both succeeded.
bool host_with_player(Node* host, uint32_t flags, uint32_t* player) {
    SessionDesc desc{};
    desc.flags = flags;
    std::memcpy(desc.application_guid, application_guid, 16);
    desc.max_players = 8;
    return engine_host(&host->engine, desc, "Game", "", 0) == result::ok &&
           engine_create_player(&host->engine, "host", "host", nullptr, 0, 0, player) == result::ok;
}

/// Searches for the one hosted game, joins it and creates one application player.
///
/// @param joiner Machine joining.
/// @param[out] player The player's id.
/// @return True when every step succeeded.
bool join_with_player(Node* joiner, uint32_t* player) {
    if (engine_enum_sessions(&joiner->engine, game_application(), everywhere, 0) != result::ok)
        return false;
    deliver_all(0);
    if (joiner->engine.session_count != 1 ||
        engine_join(&joiner->engine, joiner->engine.sessions[0].instance, nullptr, 0) != result::ok)
        return false;
    deliver_all(0);
    if (engine_join_status(&joiner->engine) != result::ok ||
        engine_create_player(&joiner->engine, "joiner", "joiner", nullptr, 0, 0, player) !=
            result::connecting)
        return false;
    deliver_all(0);
    return engine_create_player_status(&joiner->engine, player) == result::ok;
}

/// Receives every queued message and returns the types of the system messages among them, in order.
///
/// @param e Engine whose queue is emptied.
/// @return The types.
Types system_types(Engine* e) {
    Types types;
    uint8_t buffer[1024];
    uint32_t from = 0, to = 0, size = sizeof buffer;
    while (engine_receive(e, &from, &to, buffer, &size) == result::ok) {
        if (from == system_message_sender_id && size >= 4)
            types.push_back(load_u32(buffer));
        size = sizeof buffer;
    }
    return types;
}

/// Receives the next queued message, which must be a system message.
///
/// @param e Engine whose queue is read.
/// @return The message's bytes, or none when the next message is not a system message.
Bytes next_system_message(Engine* e) {
    uint8_t buffer[1024];
    uint32_t from = 1, to = 0, size = sizeof buffer;
    if (engine_receive(e, &from, &to, buffer, &size) != result::ok ||
        from != system_message_sender_id)
        return {};
    return Bytes(buffer, buffer + size);
}

/// Counts the control messages sent with a command, to one machine or to any.
///
/// @param command Command word.
/// @param to Machine addressed, or null for any.
/// @return The count.
std::size_t count_sent(uint16_t command, const Node* to = nullptr) {
    std::size_t n = 0;
    Message m{};
    for (const auto& packet : g_wire->sent)
        if ((to == nullptr || packet.to == to) &&
            decode_message(packet.bytes.data(), packet.bytes.size(), &m) == ParseError::ok &&
            m.command == command)
            ++n;
    return n;
}

/// Command word of one in-flight or sent packet, or 0 when it is not a control message.
///
/// @param packet Packet to read.
/// @return The command word.
uint16_t packet_command(const Wire::Packet& packet) {
    Message m{};
    if (decode_message(packet.bytes.data(), packet.bytes.size(), &m) != ParseError::ok)
        return 0;
    return m.command;
}

/// Delivers one packet to its machine.
///
/// @param packet Packet to deliver.
/// @param now Current time in milliseconds.
void deliver_packet(const Wire::Packet& packet, uint32_t now) {
    if (packet.to == nullptr || packet.to->silent)
        return;
    if (packet.stream)
        engine_on_stream(
            &packet.to->engine, packet.from, packet.bytes.data(), packet.bytes.size(), now
        );
    else
        engine_on_datagram(
            &packet.to->engine, packet.from, packet.bytes.data(), packet.bytes.size(), now
        );
}

/// Delivers the first in-flight packet.
///
/// @param now Current time in milliseconds.
void deliver_front(uint32_t now) {
    if (g_wire->in_flight.empty())
        return;
    const Wire::Packet packet = g_wire->in_flight.front();
    g_wire->in_flight.erase(g_wire->in_flight.begin());
    deliver_packet(packet, now);
}

/// Delivers in-flight packets except those `hold` keeps, which stay in order at the front.
///
/// Packets sent while delivering are delivered or held by the same rule.
///
/// @param hold Tells which packets to keep.
/// @param now Current time in milliseconds.
void deliver_except(bool (*hold)(const Wire::Packet&), uint32_t now) {
    std::vector<Wire::Packet> held;
    for (int guard = 0; guard < 1000 && !g_wire->in_flight.empty(); ++guard) {
        const Wire::Packet packet = g_wire->in_flight.front();
        g_wire->in_flight.erase(g_wire->in_flight.begin());
        if (hold != nullptr && hold(packet)) {
            held.push_back(packet);
            continue;
        }
        deliver_packet(packet, now);
    }
    g_wire->in_flight.insert(g_wire->in_flight.begin(), held.begin(), held.end());
}

/// Tells whether a packet is a request to be admitted.
///
/// @param packet Packet to test.
/// @return True for an AddForwardRequest.
bool is_admission(const Wire::Packet& packet) {
    return packet_command(packet) == command::add_forward_request;
}

/// Tells whether a packet is an admission or a player announcement.
///
/// @param packet Packet to test.
/// @return True for an AddForwardRequest or a CreatePlayer.
bool is_admission_or_announcement(const Wire::Packet& packet) {
    const uint16_t word = packet_command(packet);
    return word == command::add_forward_request || word == command::create_player;
}

/// Tells whether a roster packet names a player.
///
/// @param packet SuperEnumPlayersReply to read.
/// @param id Player id.
/// @return True when the roster lists the id.
bool roster_names(const Wire::Packet& packet, uint32_t id) {
    Message m{};
    if (decode_message(packet.bytes.data(), packet.bytes.size(), &m) != ParseError::ok)
        return false;
    for (uint32_t i = 0; i < m.roster_count; ++i)
        if (m.roster[i].id == id)
            return true;
    return false;
}

/// Tells whether a machine was sent a CreatePlayer for an id.
///
/// @param to Machine addressed.
/// @param id Player id.
/// @return True when such an announcement was sent.
bool announced_player_to(const Node* to, uint32_t id) {
    Message m{};
    for (const auto& packet : g_wire->sent)
        if (packet.to == to &&
            decode_message(packet.bytes.data(), packet.bytes.size(), &m) == ParseError::ok &&
            m.command == command::create_player && m.player.id == id)
            return true;
    return false;
}

/// Tells whether a machine holds an application player.
///
/// @param e Engine to search.
/// @param id Player id.
/// @return True when that player is present and is not a system player.
bool has_application_player(const Engine& e, uint32_t id) {
    const EnginePlayer* player = engine_find_player(&e, id);
    return player != nullptr && (player->info.flags & player_flag::system_player) == 0;
}

/// Runs the ping timer of every machine still answering, then delivers what they sent.
///
/// @param now Current time in milliseconds.
void poll_all(uint32_t now) {
    for (Node* n : g_wire->nodes)
        if (n != nullptr && !n->silent)
            engine_poll(&n->engine, now);
    deliver_all(now);
}

/// Tells whether the ids of a session's players occupy distinct slots of the name server's table.
///
/// @param ids Player ids.
/// @param key The session's player-id key.
/// @return True when no two ids share a slot.
bool distinct_slots(const std::vector<uint32_t>& ids, uint32_t key) {
    for (std::size_t i = 0; i < ids.size(); ++i)
        for (std::size_t j = i + 1; j < ids.size(); ++j)
            if (((ids[i] ^ key) & 0xffff) == ((ids[j] ^ key) & 0xffff))
                return false;
    return true;
}

// When the host's machine leaves, the machine whose system player has the
// lowest id takes the name server's place: it tells its own players with
// 0x0101, announces itself to the other machine, answers searches and takes
// new machines in with ids under the session's key.
void host_leaves_and_the_lowest_system_player_takes_its_place() {
    current_test = "host_leaves_and_the_lowest_system_player_takes_its_place";
    Wire wire;
    g_wire = &wire;
    auto a = make_node(1, 2300, 21);
    auto b = make_node(2, 2301, 23);
    auto c = make_node(3, 2302, 25);
    wire.nodes[0] = a.get();
    wire.nodes[1] = b.get();
    wire.nodes[2] = c.get();
    uint32_t a_player = 0, b_player = 0, c_player = 0;
    CHECK(host_with_player(a.get(), session_flag::migrate_host, &a_player));
    CHECK(join_with_player(b.get(), &b_player));
    CHECK(join_with_player(c.get(), &c_player));
    const uint32_t key = a->engine.desc.reserved[0];
    uint8_t instance[16];
    std::memcpy(instance, a->engine.desc.instance_guid, 16);
    (void)system_types(&b->engine);
    (void)system_types(&c->engine);
    Node* lower = b->engine.system_id < c->engine.system_id ? b.get() : c.get();
    Node* higher = lower == b.get() ? c.get() : b.get();
    const uint32_t higher_player = higher == b.get() ? b_player : c_player;
    wire.sent.clear();

    engine_close(&a->engine);
    deliver_all(0);
    CHECK(lower->engine.state == EngineState::open_host);
    CHECK(higher->engine.state == EngineState::open_client);
    CHECK(lower->engine.name_server_id == lower->engine.system_id);
    CHECK(
        higher->engine.name_server_id == lower->engine.system_id &&
        !higher->engine.awaiting_name_server
    );
    CHECK(higher->engine.name_server.port == lower->engine.config.stream.port);
    CHECK(system_types(&lower->engine) == (Types{destroyed, became_host}));
    CHECK(system_types(&higher->engine) == (Types{destroyed}));

    Message m{};
    Bytes bytes;
    CHECK(count_sent(command::i_am_name_server) == 1);
    CHECK(last_sent(command::i_am_name_server, &m, &bytes));
    CHECK(m.id_to == higher->engine.system_id && m.player_id == lower->engine.system_id);
    CHECK(
        m.flags == (player_flag::system_player | player_flag::name_server | player_flag::in_group)
    );
    CHECK(
        m.player.has_addresses && address_ip_is_zero(m.player.stream) &&
        address_ip_is_zero(m.player.datagram)
    );
    CHECK(m.player.stream.port == lower->engine.config.stream.port);
    CHECK(m.player.datagram.port == lower->engine.config.datagram.port);
    CHECK(bytes.size() == header_bytes + 16 + name_server_addresses_bytes);
    CHECK(
        bytes.size() >= header_bytes + 16 &&
        load_u32(bytes.data() + header_bytes + 12) == name_server_addresses_bytes
    );
    const EnginePlayer* announced = engine_find_player(&higher->engine, lower->engine.system_id);
    CHECK(announced != nullptr && (announced->info.flags & player_flag::name_server) != 0);

    // A new machine finds the game at the new name server and joins it.
    auto d = make_node(4, 2303, 27);
    wire.nodes[3] = d.get();
    uint32_t d_player = 0;
    CHECK(join_with_player(d.get(), &d_player));
    CHECK(
        d->engine.session_count == 1 &&
        d->engine.sessions[0].host.port == lower->engine.config.stream.port
    );
    CHECK(
        d->engine.desc.reserved[0] == key &&
        std::memcmp(d->engine.desc.instance_guid, instance, 16) == 0
    );
    CHECK(d->engine.name_server_id == lower->engine.system_id);
    const uint32_t lower_player = lower == b.get() ? b_player : c_player;
    CHECK(distinct_slots(
        {lower->engine.system_id,
         lower_player,
         higher->engine.system_id,
         higher_player,
         d->engine.system_id,
         d_player},
        key
    ));
    CHECK(engine_find_player(&higher->engine, d->engine.system_id) != nullptr);
    CHECK(system_types(&higher->engine) == (Types{created}));
    CHECK(system_types(&lower->engine) == (Types{created}));

    // The other machine's next player takes its id from the new name server.
    uint32_t second = 0;
    CHECK(
        engine_create_player(&higher->engine, "second", "second", nullptr, 0, 0, &second) ==
        result::connecting
    );
    deliver_all(0);
    CHECK(engine_create_player_status(&higher->engine, &second) == result::ok);
    CHECK(engine_find_player(&lower->engine, second) != nullptr);
    CHECK(engine_find_player(&d->engine, second) != nullptr);
    g_wire = nullptr;
}

// An announcement that reaches a machine before the old name server's
// departure does is taken at once; the departure then elects no one.
void an_announcement_ahead_of_the_departure_is_taken() {
    current_test = "an_announcement_ahead_of_the_departure_is_taken";
    Wire wire;
    g_wire = &wire;
    auto a = make_node(1, 2300, 31);
    auto b = make_node(2, 2301, 33);
    auto c = make_node(3, 2302, 35);
    wire.nodes[0] = a.get();
    wire.nodes[1] = b.get();
    wire.nodes[2] = c.get();
    uint32_t a_player = 0, b_player = 0, c_player = 0;
    CHECK(host_with_player(a.get(), session_flag::migrate_host, &a_player));
    CHECK(join_with_player(b.get(), &b_player));
    CHECK(join_with_player(c.get(), &c_player));
    (void)system_types(&b->engine);
    (void)system_types(&c->engine);
    Node* lower = b->engine.system_id < c->engine.system_id ? b.get() : c.get();
    Node* higher = lower == b.get() ? c.get() : b.get();

    engine_close(&a->engine);
    // The machine taking the place hears the departure first, and its
    // announcement overtakes the departure on its way to the other machine.
    auto& flight = wire.in_flight;
    std::stable_partition(flight.begin(), flight.end(), [&](const Wire::Packet& p) {
        return p.to == lower;
    });
    while (!flight.empty() && flight.front().to == lower) {
        const auto packet = flight.front();
        flight.erase(flight.begin());
        engine_on_stream(&lower->engine, packet.from, packet.bytes.data(), packet.bytes.size(), 0);
    }
    std::stable_partition(flight.begin(), flight.end(), [](const Wire::Packet& p) {
        Message m{};
        return decode_message(p.bytes.data(), p.bytes.size(), &m) == ParseError::ok &&
               m.command == command::i_am_name_server;
    });
    deliver_all(0);
    CHECK(lower->engine.state == EngineState::open_host);
    CHECK(higher->engine.state == EngineState::open_client && !higher->engine.awaiting_name_server);
    CHECK(higher->engine.name_server_id == lower->engine.system_id);
    CHECK(engine_find_player(&higher->engine, a->engine.system_id) == nullptr);
    CHECK(system_types(&higher->engine) == (Types{destroyed}));
    g_wire = nullptr;
}

// A name server that hears another machine announce itself tells it that
// it is not in the session, and that machine loses the session.
void a_name_server_turns_away_a_rival() {
    current_test = "a_name_server_turns_away_a_rival";
    Wire wire;
    g_wire = &wire;
    auto a = make_node(1, 2300, 41);
    auto b = make_node(2, 2301, 43);
    wire.nodes[0] = a.get();
    wire.nodes[1] = b.get();
    uint32_t a_player = 0, b_player = 0;
    CHECK(host_with_player(a.get(), session_flag::migrate_host, &a_player));
    CHECK(join_with_player(b.get(), &b_player));
    (void)system_types(&b->engine);

    uint8_t announcement[256];
    const Address b_stream{{0, 0, 0, 0}, b->engine.config.stream.port};
    const Address b_datagram{{0, 0, 0, 0}, b->engine.config.datagram.port};
    const std::size_t n = encode_i_am_name_server(
        b_stream,
        a->engine.system_id,
        b->engine.system_id,
        player_flag::system_player | player_flag::name_server | player_flag::in_group,
        b_stream,
        b_datagram,
        announcement,
        sizeof announcement
    );
    CHECK(n == header_bytes + 16 + name_server_addresses_bytes);
    engine_on_stream(&a->engine, b->source, announcement, n, 0);
    Message m{};
    Bytes bytes;
    CHECK(last_sent(command::you_are_dead, &m, &bytes) && bytes.size() == header_bytes);
    CHECK(m.reply_to.port == a->engine.config.stream.port);
    deliver_all(0);
    CHECK(system_types(&b->engine) == (Types{lost}));
    CHECK(b->engine.session_lost && engine_find_player(&b->engine, a_player) == nullptr);
    CHECK(engine_find_player(&b->engine, b_player) != nullptr);
    CHECK(
        a->engine.state == EngineState::open_host && a->engine.name_server_id == a->engine.system_id
    );
    g_wire = nullptr;
}

// Without the migrate-host flag the session is lost when the host leaves.
void without_migration_the_session_is_lost_with_its_host() {
    current_test = "without_migration_the_session_is_lost_with_its_host";
    Wire wire;
    g_wire = &wire;
    auto a = make_node(1, 2300, 51);
    auto b = make_node(2, 2301, 53);
    wire.nodes[0] = a.get();
    wire.nodes[1] = b.get();
    uint32_t a_player = 0, b_player = 0;
    CHECK(host_with_player(a.get(), 0, &a_player));
    CHECK(join_with_player(b.get(), &b_player));
    (void)system_types(&b->engine);
    wire.sent.clear();
    engine_close(&a->engine);
    deliver_all(0);
    CHECK(system_types(&b->engine) == (Types{destroyed, lost}));
    CHECK(b->engine.state == EngineState::open_client && b->engine.session_lost);
    CHECK(count_sent(command::i_am_name_server) == 0);
    g_wire = nullptr;
}

// With the keep-alive flag the name server pings every machine it has not
// heard from since the ping timer last elapsed, 35 s apart; the others ping
// the name server alone. A ping is answered with its player id and tick
// echoed. A machine due its ninth unanswered ping is dropped with its
// players; the other machines, which do not watch it, keep it.
void keep_alive_drops_a_machine_that_stops_answering() {
    current_test = "keep_alive_drops_a_machine_that_stops_answering";
    Wire wire;
    g_wire = &wire;
    auto a = make_node(1, 2300, 61);
    auto b = make_node(2, 2301, 63);
    auto c = make_node(3, 2302, 65);
    wire.nodes[0] = a.get();
    wire.nodes[1] = b.get();
    wire.nodes[2] = c.get();
    uint32_t a_player = 0, b_player = 0, c_player = 0;
    CHECK(
        host_with_player(a.get(), session_flag::migrate_host | session_flag::keep_alive, &a_player)
    );
    CHECK(join_with_player(b.get(), &b_player));
    CHECK(join_with_player(c.get(), &c_player));
    (void)system_types(&a->engine);
    wire.sent.clear();

    uint32_t now = 1000;
    poll_all(now); // the timers start
    CHECK(count_sent(command::ping) == 0);
    now += ping_period_ms - 1;
    poll_all(now);
    CHECK(count_sent(command::ping) == 0);
    now += 1;
    poll_all(now);
    CHECK(count_sent(command::ping, b.get()) == 1 && count_sent(command::ping, c.get()) == 1);
    CHECK(count_sent(command::ping, a.get()) == 2);
    Message m{};
    bool echoed = false;
    for (const auto& packet : wire.sent)
        if (packet.to == a.get() &&
            decode_message(packet.bytes.data(), packet.bytes.size(), &m) == ParseError::ok &&
            m.command == command::ping_reply)
            echoed = echoed || (m.player_id == a->engine.system_id && m.tick == now);
    CHECK(echoed);
    CHECK(count_sent(command::ping_reply) == 4);

    c->silent = true;
    wire.sent.clear();
    bool dropped_early = false;
    for (int period = 0; period < 20 && engine_find_player(&a->engine, c_player) != nullptr;
         ++period) {
        dropped_early = dropped_early || !system_types(&a->engine).empty();
        now += ping_period_ms;
        poll_all(now);
    }
    CHECK(!dropped_early);
    CHECK(count_sent(command::ping, c.get()) == max_unanswered_pings);
    CHECK(engine_find_player(&a->engine, c_player) == nullptr);
    CHECK(engine_find_player(&a->engine, c->engine.system_id) == nullptr);
    CHECK(system_types(&a->engine) == (Types{destroyed}));
    CHECK(engine_find_player(&a->engine, b_player) != nullptr);
    CHECK(engine_find_player(&b->engine, c_player) != nullptr);
    std::size_t pings_from_b = 0;
    for (const auto& packet : wire.sent)
        if (packet.to == c.get() && address_equal(packet.from, b->source) &&
            decode_message(packet.bytes.data(), packet.bytes.size(), &m) == ParseError::ok &&
            m.command == command::ping)
            ++pings_from_b;
    CHECK(pings_from_b == 0);
    g_wire = nullptr;
}

// A machine that stops hearing the name server drops it after eight
// unanswered pings, and, the session allowing it, takes its place.
void keep_alive_replaces_a_silent_name_server() {
    current_test = "keep_alive_replaces_a_silent_name_server";
    Wire wire;
    g_wire = &wire;
    auto a = make_node(1, 2300, 71);
    auto b = make_node(2, 2301, 73);
    wire.nodes[0] = a.get();
    wire.nodes[1] = b.get();
    uint32_t a_player = 0, b_player = 0;
    CHECK(
        host_with_player(a.get(), session_flag::migrate_host | session_flag::keep_alive, &a_player)
    );
    CHECK(join_with_player(b.get(), &b_player));
    (void)system_types(&b->engine);
    a->silent = true;
    wire.sent.clear();
    uint32_t now = 5000;
    poll_all(now);
    for (int period = 0; period < 20 && b->engine.state == EngineState::open_client; ++period) {
        now += ping_period_ms;
        poll_all(now);
    }
    CHECK(count_sent(command::ping, a.get()) == max_unanswered_pings);
    CHECK(
        b->engine.state == EngineState::open_host && b->engine.name_server_id == b->engine.system_id
    );
    CHECK(system_types(&b->engine) == (Types{destroyed, became_host}));
    g_wire = nullptr;
}

// While a new name server is awaited the timer runs without the keep-alive
// flag, pinging every other machine; when the machine expected to take the
// place never answers, it is dropped and the election runs again.
void an_awaited_name_server_that_never_answers_is_dropped() {
    current_test = "an_awaited_name_server_that_never_answers_is_dropped";
    Wire wire;
    g_wire = &wire;
    auto a = make_node(1, 2300, 81);
    auto b = make_node(2, 2301, 83);
    auto c = make_node(3, 2302, 85);
    wire.nodes[0] = a.get();
    wire.nodes[1] = b.get();
    wire.nodes[2] = c.get();
    uint32_t a_player = 0, b_player = 0, c_player = 0;
    CHECK(host_with_player(a.get(), session_flag::migrate_host, &a_player));
    CHECK(join_with_player(b.get(), &b_player));
    CHECK(join_with_player(c.get(), &c_player));
    Node* lower = b->engine.system_id < c->engine.system_id ? b.get() : c.get();
    Node* higher = lower == b.get() ? c.get() : b.get();
    (void)system_types(&higher->engine);

    // Without the keep-alive flag nothing is pinged.
    uint32_t now = 1000;
    poll_all(now);
    poll_all(now + 3 * ping_period_ms);
    CHECK(count_sent(command::ping) == 0);

    lower->silent = true;
    engine_close(&a->engine);
    deliver_all(now);
    CHECK(higher->engine.awaiting_name_server && higher->engine.name_server_id == 0);
    CHECK(system_types(&higher->engine) == (Types{destroyed}));
    wire.sent.clear();
    poll_all(now);
    for (int period = 0; period < 20 && higher->engine.awaiting_name_server; ++period) {
        now += ping_period_ms;
        poll_all(now);
    }
    CHECK(count_sent(command::ping, lower) == max_unanswered_pings);
    CHECK(count_sent(command::ping) == max_unanswered_pings);
    CHECK(higher->engine.state == EngineState::open_host);
    CHECK(system_types(&higher->engine) == (Types{destroyed, became_host}));
    g_wire = nullptr;
}

// A ping from a player the session does not hold is answered by the name
// server with the message that it is not in the session, and ignored by the
// other machines.
void pings_from_strangers() {
    current_test = "pings_from_strangers";
    Wire wire;
    g_wire = &wire;
    auto a = make_node(1, 2300, 91);
    auto b = make_node(2, 2301, 93);
    auto stranger = make_node(9, 2309, 95);
    stranger->silent = true;
    wire.nodes[0] = a.get();
    wire.nodes[1] = b.get();
    wire.nodes[2] = stranger.get();
    uint32_t a_player = 0, b_player = 0;
    CHECK(host_with_player(a.get(), session_flag::migrate_host, &a_player));
    CHECK(join_with_player(b.get(), &b_player));
    wire.sent.clear();
    uint8_t ping[64];
    const std::size_t n =
        encode_ping(stranger->engine.config.stream, command::ping, 0x1234, 77, ping, sizeof ping);
    engine_on_stream(&b->engine, stranger->source, ping, n, 0);
    CHECK(wire.sent.empty());
    engine_on_stream(&a->engine, stranger->source, ping, n, 0);
    CHECK(count_sent(command::you_are_dead, stranger.get()) == 1 && wire.sent.size() == 1);
    const std::size_t reply = encode_ping(
        stranger->engine.config.stream, command::ping_reply, 0x1234, 77, ping, sizeof ping
    );
    engine_on_stream(&a->engine, stranger->source, ping, reply, 0);
    CHECK(count_sent(command::you_are_dead, stranger.get()) == 2);
    g_wire = nullptr;
}

// A machine renaming its player or replacing its data tells every other
// machine, whose players are told with 0x0103 or 0x0102; with the
// no-data-messages flag data changes stay on the machine.
void player_name_and_data_changes_reach_the_other_machines() {
    current_test = "player_name_and_data_changes_reach_the_other_machines";
    Wire wire;
    g_wire = &wire;
    auto a = make_node(1, 2300, 101);
    auto b = make_node(2, 2301, 103);
    auto c = make_node(3, 2302, 105);
    wire.nodes[0] = a.get();
    wire.nodes[1] = b.get();
    wire.nodes[2] = c.get();
    uint32_t a_player = 0, b_player = 0, c_player = 0;
    CHECK(host_with_player(a.get(), session_flag::migrate_host, &a_player));
    CHECK(join_with_player(b.get(), &b_player));
    CHECK(join_with_player(c.get(), &c_player));
    (void)system_types(&a->engine);
    (void)system_types(&b->engine);
    (void)system_types(&c->engine);
    wire.sent.clear();

    CHECK(engine_set_player_name(&b->engine, b_player, "nick", "Nick Name") == result::ok);
    CHECK(count_sent(command::player_name_changed) == 2);
    Message m{};
    Bytes bytes;
    CHECK(last_sent(command::player_name_changed, &m, &bytes));
    CHECK(
        m.id_to == 0 && m.player_id == b_player && m.player.has_short_name && m.player.has_long_name
    );
    CHECK(
        std::strcmp(m.player.short_name, "nick") == 0 &&
        std::strcmp(m.player.long_name, "Nick Name") == 0
    );
    CHECK(bytes.size() == header_bytes + 16 + 2 * (4 + 1) + 2 * (9 + 1));
    CHECK(bytes.size() >= header_bytes + 16 && load_u32(bytes.data() + header_bytes + 8) == 0x18);
    CHECK(
        bytes.size() >= header_bytes + 16 &&
        load_u32(bytes.data() + header_bytes + 12) == 0x18 + 2 * (4 + 1)
    );
    deliver_all(0);
    for (Node* other : {a.get(), c.get()}) {
        const EnginePlayer* copy = engine_find_player(&other->engine, b_player);
        CHECK(copy != nullptr && std::strcmp(copy->info.long_name, "Nick Name") == 0);
        const Bytes image = next_system_message(&other->engine);
        PlayerNameView view{};
        CHECK(image.size() >= 4 && load_u32(image.data()) == name_changed);
        CHECK(decode_player_name_image(image.data(), image.size(), &view) && view.id == b_player);
        CHECK(view.short_name != nullptr && std::strcmp(view.short_name, "nick") == 0);
        CHECK(view.long_name != nullptr && std::strcmp(view.long_name, "Nick Name") == 0);
    }
    CHECK(system_types(&b->engine).empty());

    // A name change may drop a name.
    CHECK(engine_set_player_name(&b->engine, b_player, "solo", nullptr) == result::ok);
    CHECK(last_sent(command::player_name_changed, &m, &bytes) && !m.player.has_long_name);
    CHECK(bytes.size() >= header_bytes + 16 && load_u32(bytes.data() + header_bytes + 12) == 0);
    deliver_all(0);
    {
        const Bytes image = next_system_message(&a->engine);
        PlayerNameView view{};
        CHECK(
            decode_player_name_image(image.data(), image.size(), &view) && view.long_name == nullptr
        );
        CHECK(view.short_name != nullptr && std::strcmp(view.short_name, "solo") == 0);
    }
    CHECK(system_types(&c->engine) == (Types{name_changed}));

    const uint8_t data[3] = {7, 8, 9};
    CHECK(engine_set_player_data(&b->engine, b_player, data, sizeof data) == result::ok);
    CHECK(last_sent(command::player_data_changed, &m, &bytes));
    CHECK(m.player_id == b_player && m.player.data_size == 3 && m.player.data[2] == 9);
    CHECK(bytes.size() == header_bytes + 16 + 3);
    CHECK(bytes.size() >= header_bytes + 16 && load_u32(bytes.data() + header_bytes + 12) == 0x18);
    deliver_all(0);
    (void)system_types(&a->engine);
    {
        const Bytes image = next_system_message(&c->engine);
        PlayerDataView view{};
        CHECK(image.size() >= 4 && load_u32(image.data()) == data_changed);
        CHECK(decode_player_data_image(image.data(), image.size(), &view) && view.id == b_player);
        CHECK(view.data_size == 3 && view.data != nullptr && view.data[0] == 7);
    }
    const EnginePlayer* copy = engine_find_player(&a->engine, b_player);
    CHECK(copy != nullptr && copy->info.data_size == 3 && copy->info.data[1] == 8);

    // Only this machine's application players can be changed here.
    CHECK(engine_set_player_name(&b->engine, a_player, "x", "x") == result::invalid_player);
    CHECK(
        engine_set_player_name(&b->engine, b->engine.system_id, "x", "x") == result::invalid_player
    );
    CHECK(engine_set_player_data(&b->engine, b_player, nullptr, 1) == result::invalid_params);
    CHECK(
        engine_set_player_data(&b->engine, b_player, data, max_player_data_bytes + 1) ==
        result::invalid_params
    );

    // With the no-data-messages flag the change stays here.
    SessionDesc quiet = a->engine.desc;
    quiet.flags |= session_flag::no_data_messages;
    CHECK(engine_set_session_desc(&a->engine, quiet, "Game", "") == result::ok);
    deliver_all(0);
    const std::size_t before = count_sent(command::player_data_changed);
    CHECK(engine_set_player_data(&b->engine, b_player, data, 1) == result::ok);
    CHECK(count_sent(command::player_data_changed) == before);
    g_wire = nullptr;
}

// The name server announcement, the rejection and the name and data
// changes decode as they were encoded; malformed ones are refused.
void name_server_and_player_change_messages_round_trip() {
    current_test = "name_server_and_player_change_messages_round_trip";
    const Address from{{10, 1, 2, 3}, 2305};
    uint8_t out[512];
    Message m{};

    const Address stream{{0, 0, 0, 0}, 2305};
    const Address datagram{{0, 0, 0, 0}, 2355};
    std::size_t n =
        encode_i_am_name_server(from, 0x11, 0x22, 0x7, stream, datagram, out, sizeof out);
    CHECK(n == header_bytes + 16 + name_server_addresses_bytes);
    CHECK(decode_message(out, n, &m) == ParseError::ok && m.command == command::i_am_name_server);
    CHECK(
        m.id_to == 0x11 && m.player_id == 0x22 && m.flags == 0x7 && address_equal(m.reply_to, from)
    );
    CHECK(
        m.player.has_addresses && address_equal(m.player.stream, stream) &&
        address_equal(m.player.datagram, datagram)
    );
    store_u32(out + header_bytes + 12, 0x40);
    CHECK(decode_message(out, n, &m) == ParseError::truncated);
    CHECK(decode_message(out, header_bytes + 8, &m) == ParseError::truncated);
    CHECK(encode_i_am_name_server(from, 0x11, 0x22, 0x7, stream, datagram, out, 0x3b) == 0);

    n = encode_you_are_dead(from, out, sizeof out);
    CHECK(
        n == header_bytes && decode_message(out, n, &m) == ParseError::ok &&
        m.command == command::you_are_dead
    );

    const uint8_t data[5] = {1, 2, 3, 4, 5};
    n = encode_player_data_changed(from, 0, 0x33, data, sizeof data, out, sizeof out);
    CHECK(n == header_bytes + 16 + 5);
    CHECK(
        decode_message(out, n, &m) == ParseError::ok && m.command == command::player_data_changed
    );
    CHECK(
        m.player_id == 0x33 && m.player.data_size == 5 && std::memcmp(m.player.data, data, 5) == 0
    );
    CHECK(decode_message(out, n - 1, &m) == ParseError::truncated);
    store_u32(out + header_bytes + 12, 0x400);
    CHECK(decode_message(out, n, &m) == ParseError::bad_offset);
    CHECK(encode_player_data_changed(from, 0, 0x33, nullptr, 1, out, sizeof out) == 0);
    n = encode_player_data_changed(from, 0, 0x33, nullptr, 0, out, sizeof out);
    CHECK(decode_message(out, n, &m) == ParseError::ok && m.player.data_size == 0);
    uint8_t big[max_player_data_bytes + 1]{};
    n = encode_player_data_changed(from, 0, 0x33, big, sizeof big, out, sizeof out);
    CHECK(decode_message(out, n, &m) == ParseError::unsupported);

    n = encode_player_name_changed(from, 0, 0x44, "ab", "Long", out, sizeof out);
    CHECK(n == header_bytes + 16 + 6 + 10);
    CHECK(
        decode_message(out, n, &m) == ParseError::ok && m.command == command::player_name_changed
    );
    CHECK(
        m.player_id == 0x44 && m.player.has_short_name &&
        std::strcmp(m.player.short_name, "ab") == 0
    );
    CHECK(m.player.has_long_name && std::strcmp(m.player.long_name, "Long") == 0);
    CHECK(decode_message(out, n - 2, &m) == ParseError::truncated);
    store_u32(out + header_bytes + 8, 0x300);
    CHECK(decode_message(out, n, &m) == ParseError::bad_offset);
    n = encode_player_name_changed(from, 0, 0x44, nullptr, nullptr, out, sizeof out);
    CHECK(n == header_bytes + 16 && decode_message(out, n, &m) == ParseError::ok);
    CHECK(!m.player.has_short_name && !m.player.has_long_name);

    // System message images: short, another type or data outside the image.
    uint8_t image[system_message::player_data_bytes + 4]{};
    store_u32(image, data_changed);
    store_u32(image + 4, system_message::player_type_player);
    store_u32(image + system_message::player_data_id, 0x55);
    store_u32(image + system_message::player_data_data, system_message::player_data_bytes);
    store_u32(image + system_message::player_data_size, 4);
    PlayerDataView data_view{};
    CHECK(decode_player_data_image(image, sizeof image, &data_view) && data_view.data_size == 4);
    CHECK(!decode_player_data_image(image, sizeof image - 1, &data_view));
    CHECK(!decode_player_data_image(image, system_message::player_data_bytes - 1, &data_view));
    store_u32(image, name_changed);
    CHECK(!decode_player_data_image(image, sizeof image, &data_view));
    uint8_t names[system_message::player_name_bytes + 2]{};
    store_u32(names, name_changed);
    store_u32(names + 4, system_message::player_type_player);
    store_u32(
        names + system_message::player_name_name + system_message::name_short,
        system_message::player_name_bytes
    );
    names[system_message::player_name_bytes] = 'x';
    PlayerNameView name_view{};
    CHECK(
        decode_player_name_image(names, sizeof names, &name_view) && name_view.long_name == nullptr
    );
    CHECK(!decode_player_name_image(names, sizeof names - 1, &name_view));
}

/// Hosts a game under one application GUID.
///
/// @param host Machine hosting.
/// @param application Application GUID the session description carries.
/// @return True when the host is up.
bool host_under(Node* host, const Guid& application) {
    SessionDesc desc{};
    desc.flags = session_flag::migrate_host;
    std::memcpy(desc.application_guid, application.bytes, 16);
    desc.max_players = 8;
    uint32_t player = 0;
    return engine_host(&host->engine, desc, "Game", "", 0) == result::ok &&
           engine_create_player(&host->engine, "host", "host", nullptr, 0, 0, &player) ==
               result::ok;
}

/// Searches and reports whether exactly one game came back.
///
/// @param joiner Machine searching.
/// @param application Application GUID the search asks for.
/// @return True when one game is listed.
bool finds_one_game(Node* joiner, const Guid& application) {
    if (engine_enum_sessions(&joiner->engine, application, everywhere, 0) != result::ok)
        return false;
    deliver_all(0);
    return joiner->engine.session_count == 1;
}

// A host and a joiner that name the same application GUID see each other.
// A joiner that names Total Annihilation's GUID does not see a host under
// another one, and a joiner under that other GUID does not see a host
// under Total Annihilation's.
void a_search_finds_only_a_game_under_its_application_guid() {
    current_test = "a_search_finds_only_a_game_under_its_application_guid";
    const uint8_t custom_bytes[16] = {
        0xdd,
        0xcc,
        0xbb,
        0xaa,
        0xff,
        0xee,
        0x22,
        0x11,
        0x33,
        0x44,
        0x55,
        0x66,
        0x77,
        0x88,
        0x99,
        0xaa,
    };
    Guid custom{};
    std::memcpy(custom.bytes, custom_bytes, 16);
    const Guid original = game_application();

    {
        Wire wire;
        g_wire = &wire;
        auto host = make_node(1, 2300, 41);
        auto same = make_node(2, 2301, 43);
        auto other = make_node(3, 2302, 45);
        wire.nodes[0] = host.get();
        wire.nodes[1] = same.get();
        wire.nodes[2] = other.get();
        CHECK(host_under(host.get(), custom));
        CHECK(finds_one_game(same.get(), custom));
        CHECK(
            same->engine.session_count == 1 &&
            std::memcmp(same->engine.sessions[0].desc.application_guid, custom.bytes, 16) == 0
        );
        CHECK(engine_enum_sessions(&other->engine, original, everywhere, 0) == result::ok);
        deliver_all(0);
        CHECK(other->engine.session_count == 0);
        g_wire = nullptr;
    }
    {
        Wire wire;
        g_wire = &wire;
        auto host = make_node(1, 2300, 47);
        auto same = make_node(2, 2301, 49);
        auto other = make_node(3, 2302, 51);
        wire.nodes[0] = host.get();
        wire.nodes[1] = same.get();
        wire.nodes[2] = other.get();
        CHECK(host_under(host.get(), original));
        CHECK(finds_one_game(same.get(), original));
        CHECK(engine_enum_sessions(&other->engine, custom, everywhere, 0) == result::ok);
        deliver_all(0);
        CHECK(other->engine.session_count == 0);
        g_wire = nullptr;
    }
}

// A host and one joiner exchange one player announcement: the joiner's own.
// The host's players travel in the roster, and admitting the joiner tells
// no further machine.
void a_two_player_game_announces_the_joining_player_once() {
    current_test = "a_two_player_game_announces_the_joining_player_once";
    Wire wire;
    g_wire = &wire;
    auto host = make_node(1, 2300, 81);
    auto joiner = make_node(2, 2301, 83);
    wire.nodes[0] = host.get();
    wire.nodes[1] = joiner.get();
    uint32_t host_player = 0;
    uint32_t joiner_player = 0;
    CHECK(host_with_player(host.get(), session_flag::migrate_host, &host_player));
    wire.sent.clear();
    CHECK(join_with_player(joiner.get(), &joiner_player));
    CHECK(count_sent(command::create_player) == 1);
    Message m{};
    CHECK(last_sent(command::create_player, &m));
    CHECK(m.player.id == joiner_player);
    CHECK((m.player.flags & player_flag::system_player) == 0);
    CHECK(has_application_player(host->engine, joiner_player));
    CHECK(has_application_player(joiner->engine, host_player));
    g_wire = nullptr;
}

// Three machines ask to join before the host has admitted any of them. One
// creates its player while the host is admitting another, and that player's
// announcement is still on its way to the host when the new machine's roster
// is built. Each machine that already has a player sends it straight to the
// machine it has just met, and every machine ends with every player.
void a_player_created_during_another_join_reaches_every_machine() {
    current_test = "a_player_created_during_another_join_reaches_every_machine";
    Wire wire;
    g_wire = &wire;
    auto host = make_node(1, 2300, 91);
    auto ann = make_node(2, 2301, 93);
    auto bee = make_node(3, 2302, 95);
    auto cam = make_node(4, 2303, 97);
    wire.nodes[0] = host.get();
    wire.nodes[1] = ann.get();
    wire.nodes[2] = bee.get();
    wire.nodes[3] = cam.get();
    uint32_t host_player = 0;
    CHECK(host_with_player(host.get(), session_flag::migrate_host, &host_player));

    Node* joiners[3] = {ann.get(), bee.get(), cam.get()};
    for (Node* joiner : joiners) {
        CHECK(
            engine_enum_sessions(&joiner->engine, game_application(), everywhere, 0) == result::ok
        );
    }
    deliver_all(0);
    for (Node* joiner : joiners) {
        CHECK(joiner->engine.session_count == 1);
        CHECK(
            engine_join(&joiner->engine, joiner->engine.sessions[0].instance, nullptr, 0) ==
            result::ok
        );
    }
    // All three admissions sit at the host. None has been taken yet.
    deliver_except(is_admission, 0);
    CHECK(g_wire->in_flight.size() == 3);
    CHECK(is_admission(g_wire->in_flight[0]));
    CHECK(is_admission(g_wire->in_flight[1]));
    CHECK(is_admission(g_wire->in_flight[2]));

    // Admit the first. Its roster carries the host's player; it has none yet.
    deliver_front(0);
    deliver_except(is_admission, 0);
    CHECK(engine_join_status(&ann->engine) == result::ok);
    CHECK(g_wire->in_flight.size() == 2);

    // The first creates its player while the other two are still waiting to
    // be admitted. Hold that announcement so the host's next roster is built
    // without the player.
    uint32_t ann_player = 0;
    CHECK(
        engine_create_player(&ann->engine, "ann", "ann", nullptr, 0, 0, &ann_player) ==
        result::connecting
    );
    deliver_except(is_admission_or_announcement, 0);
    CHECK(engine_create_player_status(&ann->engine, &ann_player) == result::ok);
    CHECK(g_wire->in_flight.size() == 3);
    CHECK(is_admission(g_wire->in_flight[0]));
    CHECK(is_admission(g_wire->in_flight[1]));
    CHECK(packet_command(g_wire->in_flight[2]) == command::create_player);
    CHECK(g_wire->in_flight[2].to == host.get());
    Message held{};
    CHECK(
        decode_message(
            g_wire->in_flight[2].bytes.data(), g_wire->in_flight[2].bytes.size(), &held
        ) == ParseError::ok
    );
    CHECK(held.player.id == ann_player);
    CHECK((held.player.flags & player_flag::system_player) == 0);
    CHECK(engine_find_player(&host->engine, ann_player) == nullptr);

    // Admit the second while that announcement has not reached the host.
    deliver_front(0);
    const Wire::Packet* bee_roster = nullptr;
    for (const auto& packet : g_wire->in_flight)
        if (packet.to == bee.get() && packet_command(packet) == command::super_enum_players_reply)
            bee_roster = &packet;
    CHECK(bee_roster != nullptr && !roster_names(*bee_roster, ann_player));
    deliver_all(0);

    // The straight announcement, not the roster, is what told the others.
    CHECK(announced_player_to(bee.get(), ann_player));
    CHECK(announced_player_to(cam.get(), ann_player));
    CHECK(has_application_player(host->engine, ann_player));
    CHECK(has_application_player(bee->engine, ann_player));
    CHECK(has_application_player(cam->engine, ann_player));
    CHECK(engine_join_status(&bee->engine) == result::ok);
    CHECK(engine_join_status(&cam->engine) == result::ok);

    uint32_t bee_player = 0;
    uint32_t cam_player = 0;
    CHECK(
        engine_create_player(&bee->engine, "bee", "bee", nullptr, 0, 0, &bee_player) ==
        result::connecting
    );
    deliver_all(0);
    CHECK(engine_create_player_status(&bee->engine, &bee_player) == result::ok);
    CHECK(
        engine_create_player(&cam->engine, "cam", "cam", nullptr, 0, 0, &cam_player) ==
        result::connecting
    );
    deliver_all(0);
    CHECK(engine_create_player_status(&cam->engine, &cam_player) == result::ok);

    const uint32_t players[4] = {host_player, ann_player, bee_player, cam_player};
    const Engine* machines[4] = {&host->engine, &ann->engine, &bee->engine, &cam->engine};
    for (const Engine* machine : machines)
        for (uint32_t id : players)
            CHECK(has_application_player(*machine, id));
    g_wire = nullptr;
}

// ---- id reservations ----

/// Asks the host for a player id and reads its answer.
///
/// @param host Machine hosting.
/// @param from Machine asking; its address and stream port are the request's.
/// @param flags Player flags of the request.
/// @param now Current time in milliseconds.
/// @param[out] id The id given, or 0.
/// @return The answer's result code.
uint32_t request_id(Node* host, const Node* from, uint32_t flags, uint32_t now, uint32_t* id) {
    uint8_t bytes[256];
    const std::size_t n =
        encode_request_player_id(from->engine.config.stream, flags, bytes, sizeof bytes);
    engine_on_stream(&host->engine, from->source, bytes, n, now);
    Message m{};
    CHECK(last_sent(command::request_player_reply, &m));
    g_wire->in_flight.clear();
    *id = m.player_id;
    return m.result;
}

/// Asks the host to admit a system player, without delivering the answer.
///
/// @param host Machine hosting.
/// @param from Machine asking.
/// @param id The system player's id.
/// @param now Current time in milliseconds.
void request_admission(Node* host, const Node* from, uint32_t id, uint32_t now) {
    PlayerInfo player{};
    player.id = id;
    player.system_id = id;
    player.flags = player_flag::system_player;
    player.version = protocol_version;
    player.has_addresses = true;
    player.stream = from->engine.config.stream;
    player.datagram = from->engine.config.datagram;
    uint8_t bytes[512];
    const std::size_t n = encode_player_message(
        from->engine.config.stream,
        command::add_forward_request,
        0,
        player,
        "",
        host->engine.desc.reserved[0],
        bytes,
        sizeof bytes
    );
    CHECK(n != 0);
    engine_on_stream(&host->engine, from->source, bytes, n, now);
    g_wire->in_flight.clear();
}

constexpr uint32_t system_request = player_flag::system_player | player_flag::local;
constexpr uint32_t player_request = player_flag::local;

// An address that reserves every id and never uses one keeps nobody out.
void a_flood_of_id_requests_leaves_room_for_a_joiner() {
    current_test = "a_flood_of_id_requests_leaves_room_for_a_joiner";
    Wire wire;
    g_wire = &wire;
    auto host = make_node(1, 2300, 61);
    auto flooder = make_node(2, 2301, 63);
    auto joiner = make_node(3, 2302, 65);
    wire.nodes[0] = host.get();
    wire.nodes[1] = flooder.get();
    wire.nodes[2] = joiner.get();
    uint32_t host_player = 0, player = 0, id = 0;
    CHECK(host_with_player(host.get(), session_flag::migrate_host, &host_player));
    for (std::size_t i = 0; i < max_players; ++i)
        (void)request_id(host.get(), flooder.get(), system_request, 0, &id);
    CHECK(
        request_id(host.get(), flooder.get(), system_request, 0, &id) == result::cant_create_player
    );
    CHECK(join_with_player(joiner.get(), &player));
    CHECK(engine_find_player(&host->engine, joiner->engine.system_id) != nullptr);
    CHECK(has_application_player(host->engine, player));
    g_wire = nullptr;
}

// The places of a game's players come free of the one address that holds
// them unused, once they are old enough to have been abandoned.
void unused_player_places_give_way_to_another_machine() {
    current_test = "unused_player_places_give_way_to_another_machine";
    Wire wire;
    g_wire = &wire;
    auto host = make_node(1, 2300, 71);
    auto flooder = make_node(2, 2301, 73);
    auto joiner = make_node(3, 2302, 75);
    wire.nodes[0] = host.get();
    wire.nodes[1] = flooder.get();
    wire.nodes[2] = joiner.get();
    uint32_t host_player = 0, id = 0, first = 0;
    CHECK(host_with_player(host.get(), session_flag::migrate_host, &host_player));
    CHECK(request_id(host.get(), flooder.get(), player_request, 0, &first) == result::ok);
    for (int i = 0; i < 6; ++i)
        CHECK(request_id(host.get(), flooder.get(), player_request, 0, &id) == result::ok);
    const uint32_t later = reservation_grace_ms + 1;
    CHECK(
        request_id(host.get(), joiner.get(), player_request, reservation_grace_ms, &id) ==
        result::cant_create_player
    );
    CHECK(
        request_id(host.get(), flooder.get(), player_request, later, &id) ==
        result::cant_create_player
    );
    CHECK(request_id(host.get(), joiner.get(), player_request, later, &id) == result::ok);
    CHECK(id != 0 && id != first);
    g_wire = nullptr;
}

// One machine may ask for its system player and ten players back to back,
// and use them all afterwards.
void one_machine_reserves_a_full_set_of_players() {
    current_test = "one_machine_reserves_a_full_set_of_players";
    Wire wire;
    g_wire = &wire;
    auto host = make_node(1, 2300, 81);
    auto machine = make_node(2, 2301, 83);
    wire.nodes[0] = host.get();
    wire.nodes[1] = machine.get();
    SessionDesc desc{};
    std::memcpy(desc.application_guid, application_guid, 16);
    desc.max_players = 10;
    CHECK(engine_host(&host->engine, desc, "Game", "", 0) == result::ok);
    uint32_t system_id = 0;
    CHECK(request_id(host.get(), machine.get(), system_request, 0, &system_id) == result::ok);
    std::vector<uint32_t> ids;
    for (int i = 0; i < 10; ++i) {
        uint32_t id = 0;
        CHECK(request_id(host.get(), machine.get(), player_request, 0, &id) == result::ok);
        ids.push_back(id);
    }
    request_admission(host.get(), machine.get(), system_id, 0);
    CHECK(engine_find_player(&host->engine, system_id) != nullptr);
    for (const uint32_t id : ids) {
        PlayerInfo player{};
        player.id = id;
        player.system_id = system_id;
        player.version = protocol_version;
        uint8_t bytes[512];
        const std::size_t n = encode_player_message(
            machine->engine.config.stream,
            command::create_player,
            0,
            player,
            nullptr,
            0,
            bytes,
            sizeof bytes
        );
        engine_on_stream(&host->engine, machine->source, bytes, n, 0);
    }
    CHECK(engine_player_count(&host->engine) == 10);
    CHECK(distinct_slots(ids, host->engine.id_key));
    g_wire = nullptr;
}

// Two machines behind one address join at the same time.
void two_machines_behind_one_address_join_together() {
    current_test = "two_machines_behind_one_address_join_together";
    Wire wire;
    g_wire = &wire;
    auto host = make_node(1, 2300, 91);
    auto a = make_node(2, 2301, 93);
    auto b = make_node(2, 2302, 95);
    wire.nodes[0] = host.get();
    wire.nodes[1] = a.get();
    wire.nodes[2] = b.get();
    uint32_t host_player = 0;
    CHECK(host_with_player(host.get(), session_flag::migrate_host, &host_player));
    for (Node* n : {a.get(), b.get()})
        CHECK(engine_enum_sessions(&n->engine, game_application(), everywhere, 0) == result::ok);
    deliver_all(0);
    for (Node* n : {a.get(), b.get()}) {
        CHECK(n->engine.session_count == 1);
        CHECK(engine_join(&n->engine, n->engine.sessions[0].instance, nullptr, 0) == result::ok);
    }
    deliver_all(0);
    CHECK(engine_join_status(&a->engine) == result::ok);
    CHECK(engine_join_status(&b->engine) == result::ok);
    CHECK(a->engine.system_id != b->engine.system_id);
    CHECK(engine_find_player(&host->engine, a->engine.system_id) != nullptr);
    CHECK(engine_find_player(&host->engine, b->engine.system_id) != nullptr);
    g_wire = nullptr;
}

// Only the address that asked for an id is admitted under it, from any
// port, and only until the reservation expires.
void a_reservation_is_used_only_from_the_address_that_asked() {
    current_test = "a_reservation_is_used_only_from_the_address_that_asked";
    Wire wire;
    g_wire = &wire;
    auto host = make_node(1, 2300, 101);
    auto owner = make_node(2, 2301, 103);
    auto stranger = make_node(3, 2302, 105);
    wire.nodes[0] = host.get();
    wire.nodes[1] = owner.get();
    wire.nodes[2] = stranger.get();
    uint32_t host_player = 0, id = 0;
    CHECK(host_with_player(host.get(), session_flag::migrate_host, &host_player));
    CHECK(request_id(host.get(), owner.get(), system_request, 0, &id) == result::ok);
    request_admission(host.get(), stranger.get(), id, 0);
    Message m{};
    CHECK(last_sent(command::add_forward_reply, &m) && m.result == result::invalid_player);
    CHECK(engine_find_player(&host->engine, id) == nullptr);
    owner->source.port = 40000;
    request_admission(host.get(), owner.get(), id, 0);
    CHECK(engine_find_player(&host->engine, id) != nullptr);

    CHECK(request_id(host.get(), stranger.get(), system_request, 0, &id) == result::ok);
    engine_poll(&host->engine, reservation_timeout_ms + 1);
    request_admission(host.get(), stranger.get(), id, reservation_timeout_ms + 1);
    CHECK(engine_find_player(&host->engine, id) == nullptr);
    g_wire = nullptr;
}

constexpr Address stranger_source{{10, 9, 9, 9}, 4000};

/// Builds a control message with one of the encoders.
///
/// @param encode Writes the message into a buffer of a capacity and returns its size.
/// @return The message.
template <typename Encode>
Bytes built(Encode encode) {
    Bytes bytes(max_message_bytes);
    bytes.resize(encode(bytes.data(), bytes.size()));
    CHECK(!bytes.empty());
    return bytes;
}

/// Builds data from one player to every player, as a datagram or a stream message.
///
/// @param from Sending player.
/// @param stream True for a stream message.
/// @return The message.
Bytes data_from(uint32_t from, bool stream) {
    const uint8_t payload = 0x02;
    return built([&](uint8_t* out, std::size_t cap) {
        return stream ? encode_stream_data(Address{}, from, all_players_id, &payload, 1, out, cap)
                      : encode_datagram_data(from, all_players_id, &payload, 1, out, cap);
    });
}

/// Feeds one message to a machine.
///
/// @param to Machine receiving.
/// @param source Address the message arrives from.
/// @param stream True for a stream message, false for a datagram.
/// @param bytes The message.
/// @param now Current time in milliseconds.
void feed(Node* to, const Address& source, bool stream, const Bytes& bytes, uint32_t now = 0) {
    if (stream)
        engine_on_stream(&to->engine, source, bytes.data(), bytes.size(), now);
    else
        engine_on_datagram(&to->engine, source, bytes.data(), bytes.size(), now);
}

/// Sends one byte from a machine's player to every player.
///
/// @param from Machine sending.
/// @param player Its player.
/// @param flags Send flags.
/// @return True when it was sent.
bool say(Node* from, uint32_t player, uint32_t flags) {
    const uint8_t payload = 0x02;
    return engine_send(&from->engine, player, all_players_id, flags, &payload, 1) == result::ok;
}

/// Empties a machine's queue and counts the messages from one player.
///
/// @param e Engine whose queue is emptied.
/// @param from The player.
/// @return The count.
std::size_t heard_data(Engine* e, uint32_t from) {
    std::size_t n = 0;
    uint8_t buffer[1024];
    uint32_t sender = 0, to = 0, size = sizeof buffer;
    while (engine_receive(e, &sender, &to, buffer, &size) == result::ok) {
        n += sender == from ? 1 : 0;
        size = sizeof buffer;
    }
    return n;
}

// Every message that ends the session, changes its players or its
// description, or carries a player's data is ignored from an address that
// is no machine's of the session, by a client and by the host, and does not
// count as hearing from the machine it names. The same messages from the
// right machine are obeyed.
void a_stranger_is_not_obeyed() {
    current_test = "a_stranger_is_not_obeyed";
    Wire wire;
    g_wire = &wire;
    auto a = make_node(1, 2300, 111);
    auto b = make_node(2, 2301, 113);
    auto c = make_node(3, 2302, 115);
    wire.nodes[0] = a.get();
    wire.nodes[1] = b.get();
    wire.nodes[2] = c.get();
    uint32_t a_player = 0, b_player = 0, c_player = 0;
    CHECK(host_with_player(a.get(), session_flag::migrate_host, &a_player));
    CHECK(join_with_player(b.get(), &b_player));
    CHECK(join_with_player(c.get(), &c_player));
    for (const auto& [node, player] :
         {std::pair{a.get(), a_player}, {b.get(), b_player}, {c.get(), c_player}})
        CHECK(say(node, player, 0));
    deliver_all(0);
    (void)system_types(&a->engine);
    (void)system_types(&b->engine);

    const uint32_t c_system = c->engine.system_id;
    const auto changes = [&](uint32_t player, const Address& header) {
        const uint8_t data = 5;
        return std::vector<Bytes>{
            built([&](uint8_t* out, std::size_t cap) {
                return encode_player_name_changed(header, 0, player, "x", "x", out, cap);
            }),
            built([&](uint8_t* out, std::size_t cap) {
                return encode_player_data_changed(header, 0, player, &data, 1, out, cap);
            }),
            data_from(player, true),
            built([&](uint8_t* out, std::size_t cap) {
                return encode_delete_player(header, 0, player, out, cap);
            }),
        };
    };
    const auto announcement = [&](uint16_t word, uint32_t id, uint32_t system, uint32_t flags) {
        PlayerInfo player{};
        player.id = id;
        player.system_id = system;
        player.flags = flags;
        player.has_addresses = true;
        player.stream.port = 4000;
        player.datagram.port = 4001;
        return built([&](uint8_t* out, std::size_t cap) {
            return encode_player_message(Address{}, word, 0, player, "", 0, out, cap);
        });
    };
    const Bytes dead = built([](uint8_t* out, std::size_t cap) {
        return encode_you_are_dead(Address{}, out, cap);
    });

    for (Node* node : {b.get(), a.get()}) {
        std::vector<Bytes> forged = changes(c_player, c->engine.config.stream);
        const std::vector<Bytes> of_system = changes(c_system, c->engine.config.stream);
        forged.insert(forged.end(), of_system.begin(), of_system.end());
        forged.push_back(dead);
        forged.push_back(announcement(command::create_player, 0x7001, c_system, 0));
        forged.push_back(
            announcement(command::create_player, 0x7002, 0x7002, player_flag::system_player)
        );
        forged.push_back(
            announcement(command::add_forward, 0x7003, 0x7003, player_flag::system_player)
        );
        if (node == b.get()) {
            const std::vector<Bytes> of_host = changes(a_player, a->engine.config.stream);
            forged.insert(forged.end(), of_host.begin(), of_host.end());
            forged.push_back(built([&](uint8_t* out, std::size_t cap) {
                return encode_session_desc_changed(
                    Address{}, 0, a->engine.desc, "Taken", "", out, cap
                );
            }));
            forged.push_back(built([&](uint8_t* out, std::size_t cap) {
                return encode_i_am_name_server(
                    Address{},
                    0,
                    c_system,
                    player_flag::name_server,
                    stranger_source,
                    stranger_source,
                    out,
                    cap
                );
            }));
        } else {
            // The host knows every machine, so a player of none is refused.
            forged.push_back(announcement(command::create_player, 0x7004, 0x7005, 0));
        }
        const uint32_t chatter = engine_find_player(&node->engine, c_system)->chatter_count;
        wire.sent.clear();
        for (const Bytes& bytes : forged)
            feed(node, stranger_source, true, bytes);
        feed(node, stranger_source, false, data_from(c_player, false));
        CHECK(node->engine.queue_count == 0 && wire.sent.empty());
        CHECK(!node->engine.session_lost && node->engine.name_server_id == a->engine.system_id);
        CHECK(std::strcmp(node->engine.session_name, "Game") == 0);
        CHECK(engine_player_count(&node->engine) == 3);
        for (uint32_t id : {0x7001u, 0x7002u, 0x7003u, 0x7004u})
            CHECK(engine_find_player(&node->engine, id) == nullptr);
        const EnginePlayer* machine = engine_find_player(&node->engine, c_system);
        CHECK(machine != nullptr && machine->chatter_count == chatter);

        // Another machine of the session does not speak for this one either;
        // the machine itself does.
        const Node* other = node == b.get() ? nullptr : b.get();
        if (other != nullptr)
            for (const Bytes& bytes : changes(c_player, other->engine.config.stream))
                feed(node, other->source, true, bytes);
        CHECK(node->engine.queue_count == 0);
        for (const Bytes& bytes : changes(c_player, c->engine.config.stream))
            feed(node, c->source, true, bytes);
        CHECK(system_types(&node->engine) == (Types{name_changed, data_changed, destroyed}));
    }

    // The name server may remove another machine's player, and end the session.
    feed(c.get(), a->source, true, changes(b_player, a->engine.config.stream).back());
    CHECK(engine_find_player(&c->engine, b_player) == nullptr);
    feed(b.get(), a->source, true, dead);
    CHECK(b->engine.session_lost);
    g_wire = nullptr;
}

/// Builds the message that tells a machine it is not in the session.
///
/// @param port Stream port the message names as its sender's.
/// @return The message.
Bytes not_in_session(uint16_t port) {
    return built([port](uint8_t* out, std::size_t cap) {
        return encode_you_are_dead(Address{{0, 0, 0, 0}, port}, out, cap);
    });
}

/// Set beside the migrate-host flag in the sessions Kingdoms hosts.
constexpr uint32_t kingdoms_session_flag = 0x8000;
/// The flags of Total Annihilation's sessions and of Kingdoms', and none.
constexpr uint32_t hosted_flags[] = {
    session_flag::migrate_host, session_flag::migrate_host | kingdoms_session_flag, 0
};

// A guest that tells the host it is not in the session leaves alone: the host
// and the other guest see its player go as when it leaves, play on together,
// and another machine can still join.
void a_guest_that_disowns_the_host_leaves_alone() {
    current_test = "a_guest_that_disowns_the_host_leaves_alone";
    for (const uint32_t flags : hosted_flags) {
        Wire wire;
        g_wire = &wire;
        auto a = make_node(1, 2300, 151);
        auto b = make_node(2, 2301, 153);
        auto c = make_node(3, 2302, 155);
        auto d = make_node(4, 2303, 157);
        wire.nodes[0] = a.get();
        wire.nodes[1] = b.get();
        wire.nodes[2] = c.get();
        uint32_t a_player = 0, b_player = 0, c_player = 0, d_player = 0;
        CHECK(host_with_player(a.get(), flags, &a_player));
        CHECK(join_with_player(b.get(), &b_player));
        CHECK(join_with_player(c.get(), &c_player));
        for (Node* node : {a.get(), b.get(), c.get()})
            (void)system_types(&node->engine);

        feed(a.get(), b->source, true, not_in_session(b->engine.config.stream.port));
        deliver_all(0);
        for (Node* node : {a.get(), c.get()}) {
            const Bytes notice = next_system_message(&node->engine);
            PlayerDestroyedView left{};
            CHECK(decode_player_destroyed_image(notice.data(), notice.size(), &left));
            CHECK(left.id == b_player);
            CHECK(node->engine.queue_count == 0 && !node->engine.session_lost);
            CHECK(node->engine.name_server_id == a->engine.system_id);
            CHECK(engine_player_count(&node->engine) == 2);
            CHECK(node->engine.desc.current_players == 2);
            CHECK(engine_find_player(&node->engine, b->engine.system_id) == nullptr);
        }
        CHECK(a->engine.state == EngineState::open_host);
        // The guest is told nothing, as one that leaves is not.
        CHECK(b->engine.queue_count == 0);

        wire.nodes[3] = d.get();
        CHECK(join_with_player(d.get(), &d_player));
        for (Node* node : {a.get(), c.get(), d.get()}) {
            CHECK(has_application_player(node->engine, d_player));
            CHECK(engine_player_count(&node->engine) == 3);
        }
        (void)system_types(&a->engine);
        (void)system_types(&c->engine);
        for (const uint32_t send : {0u, send_guaranteed}) {
            CHECK(say(a.get(), a_player, send) && say(c.get(), c_player, send));
            deliver_all(0);
            CHECK(heard_data(&a->engine, c_player) == 1);
            CHECK(heard_data(&c->engine, a_player) == 1);
        }
        g_wire = nullptr;
    }
}

// The host takes out the machine the message came from and no other: not for
// a stranger, a datagram or a port nobody listens on, and of two guests
// behind one address only the one whose port the message names. While both
// have the same port, neither goes.
void a_guest_disowns_the_host_only_for_itself() {
    current_test = "a_guest_disowns_the_host_only_for_itself";
    Wire wire;
    g_wire = &wire;
    auto a = make_node(1, 2300, 161);
    auto b = make_node(2, 2301, 163);
    auto c = make_node(2, 2302, 165);
    wire.nodes[0] = a.get();
    wire.nodes[1] = b.get();
    wire.nodes[2] = c.get();
    uint32_t a_player = 0, b_player = 0, c_player = 0;
    CHECK(host_with_player(a.get(), session_flag::migrate_host, &a_player));
    CHECK(join_with_player(b.get(), &b_player));
    CHECK(join_with_player(c.get(), &c_player));
    (void)system_types(&a->engine);
    const uint16_t b_port = b->engine.config.stream.port;
    const uint16_t c_port = c->engine.config.stream.port;
    const auto everybody_stays = [&] {
        return a->engine.queue_count == 0 && a->engine.state == EngineState::open_host &&
               !a->engine.session_lost && engine_player_count(&a->engine) == 3;
    };

    feed(a.get(), stranger_source, true, not_in_session(b_port));
    CHECK(everybody_stays());
    feed(a.get(), b->source, false, not_in_session(b_port));
    CHECK(everybody_stays());
    feed(a.get(), b->source, true, not_in_session(2399));
    CHECK(everybody_stays());
    feed(a.get(), b->source, true, not_in_session(a->engine.config.stream.port));
    CHECK(everybody_stays());

    EnginePlayer* c_machine = nullptr;
    for (auto& p : a->engine.players)
        if (p.used && p.info.id == c->engine.system_id)
            c_machine = &p;
    CHECK(c_machine != nullptr);
    if (c_machine != nullptr) {
        c_machine->stream_route.port = b_port;
        feed(a.get(), b->source, true, not_in_session(b_port));
        CHECK(everybody_stays());
        c_machine->stream_route.port = c_port;
    }

    feed(a.get(), b->source, true, not_in_session(b_port));
    deliver_all(0);
    CHECK(system_types(&a->engine) == (Types{destroyed}));
    CHECK(!has_application_player(a->engine, b_player));
    CHECK(has_application_player(a->engine, c_player));
    CHECK(!has_application_player(c->engine, b_player));
    // Sent again, it finds nobody.
    feed(a.get(), b->source, true, not_in_session(b_port));
    CHECK(a->engine.queue_count == 0 && engine_player_count(&a->engine) == 2);
    g_wire = nullptr;
}

// A host that leaves, or tells its guests they are not in the session, still
// ends the room for each of them: they see its player go, on which both games
// close the room, or lose the session.
void a_host_that_leaves_ends_the_room_for_its_guests() {
    current_test = "a_host_that_leaves_ends_the_room_for_its_guests";
    for (const uint32_t flags : hosted_flags)
        for (const bool leaves : {true, false}) {
            Wire wire;
            g_wire = &wire;
            auto a = make_node(1, 2300, 171);
            auto b = make_node(2, 2301, 173);
            auto c = make_node(3, 2302, 175);
            wire.nodes[0] = a.get();
            wire.nodes[1] = b.get();
            wire.nodes[2] = c.get();
            uint32_t a_player = 0, b_player = 0, c_player = 0;
            CHECK(host_with_player(a.get(), flags, &a_player));
            CHECK(join_with_player(b.get(), &b_player));
            CHECK(join_with_player(c.get(), &c_player));
            (void)system_types(&b->engine);
            (void)system_types(&c->engine);
            if (leaves) {
                engine_close(&a->engine);
                deliver_all(0);
            } else {
                for (Node* node : {b.get(), c.get()})
                    feed(node, a->source, true, not_in_session(a->engine.config.stream.port));
            }
            for (Node* node : {b.get(), c.get()}) {
                CHECK(!has_application_player(node->engine, a_player));
                const Types types = system_types(&node->engine);
                CHECK(!types.empty() && types.front() == (leaves ? destroyed : lost));
                CHECK(node->engine.session_lost == (!leaves || flags == 0));
            }
            g_wire = nullptr;
        }
}

// While a machine joins, the answers to its requests are taken only from
// the machine it asked; the join then goes on as if nothing had come.
void a_stranger_does_not_answer_a_join() {
    current_test = "a_stranger_does_not_answer_a_join";
    Wire wire;
    g_wire = &wire;
    auto a = make_node(1, 2300, 121);
    auto b = make_node(2, 2301, 123);
    wire.nodes[0] = a.get();
    wire.nodes[1] = b.get();
    uint32_t a_player = 0;
    CHECK(host_with_player(a.get(), session_flag::migrate_host, &a_player));
    CHECK(engine_enum_sessions(&b->engine, game_application(), everywhere, 0) == result::ok);
    deliver_all(0);
    CHECK(b->engine.session_count == 1);
    CHECK(engine_join(&b->engine, b->engine.sessions[0].instance, nullptr, 0) == result::ok);
    const auto id_reply = [](uint32_t code) {
        return built([&](uint8_t* out, std::size_t cap) {
            return encode_request_player_reply(Address{}, 0x7001, code, out, cap);
        });
    };
    feed(b.get(), stranger_source, true, id_reply(result::ok));
    feed(b.get(), stranger_source, true, id_reply(result::cant_create_player));
    CHECK(engine_join_status(&b->engine) == result::connecting && b->engine.system_id == 0);
    deliver_except(is_admission, 0);
    feed(b.get(), stranger_source, true, built([](uint8_t* out, std::size_t cap) {
             return encode_add_forward_reply(Address{}, result::invalid_password, out, cap);
         }));
    feed(b.get(), stranger_source, true, built([&](uint8_t* out, std::size_t cap) {
             return encode_super_enum_players_reply(
                 Address{}, a->engine.desc, "Taken", "", nullptr, 0, out, cap
             );
         }));
    CHECK(engine_join_status(&b->engine) == result::connecting);
    deliver_all(0);
    CHECK(engine_join_status(&b->engine) == result::ok);
    CHECK(std::strcmp(b->engine.session_name, "Game") == 0);

    uint32_t b_player = 0;
    CHECK(
        engine_create_player(&b->engine, "b", "b", nullptr, 0, 0, &b_player) == result::connecting
    );
    feed(b.get(), stranger_source, true, id_reply(result::cant_create_player));
    deliver_all(0);
    CHECK(engine_create_player_status(&b->engine, &b_player) == result::ok);
    CHECK(has_application_player(a->engine, b_player));
    g_wire = nullptr;
}

// Two machines behind one router join a host outside it. The host sees both
// at the router's address and tells each that the other is there, but they
// hear each other from addresses inside. Each hears the other's data, and
// goes on when the host leaves and one takes its place. A stranger still
// speaks for neither.
void machines_behind_one_router_play_from_unadvertised_addresses() {
    current_test = "machines_behind_one_router_play_from_unadvertised_addresses";
    Wire wire;
    g_wire = &wire;
    auto a = make_node(1, 2300, 131);
    auto b = make_node(2, 2301, 133);
    auto c = make_node(2, 2302, 135);
    b->near = c.get();
    b->near_source = Address{{192, 168, 0, 2}, 0};
    c->near = b.get();
    c->near_source = Address{{192, 168, 0, 3}, 0};
    wire.nodes[0] = a.get();
    wire.nodes[1] = b.get();
    wire.nodes[2] = c.get();
    uint32_t a_player = 0, b_player = 0, c_player = 0;
    CHECK(host_with_player(a.get(), session_flag::migrate_host, &a_player));
    CHECK(join_with_player(b.get(), &b_player));
    CHECK(join_with_player(c.get(), &c_player));
    const EnginePlayer* c_machine = engine_find_player(&b->engine, c->engine.system_id);
    CHECK(c_machine != nullptr && c_machine->info.stream.ip[0] == 10);

    const auto both_speak = [&] {
        (void)system_types(&b->engine);
        (void)system_types(&c->engine);
        for (uint32_t flags : {0u, send_guaranteed}) {
            CHECK(say(b.get(), b_player, flags));
            CHECK(say(c.get(), c_player, flags));
        }
        deliver_all(0);
        CHECK(heard_data(&b->engine, c_player) == 2);
        CHECK(heard_data(&c->engine, b_player) == 2);
    };
    both_speak();
    CHECK(heard_data(&a->engine, b_player) == 2);

    engine_close(&a->engine);
    deliver_all(0);
    Node* lower = b->engine.system_id < c->engine.system_id ? b.get() : c.get();
    Node* higher = lower == b.get() ? c.get() : b.get();
    CHECK(lower->engine.state == EngineState::open_host);
    CHECK(higher->engine.name_server_id == lower->engine.system_id);
    both_speak();
    CHECK(engine_set_session_desc(&lower->engine, lower->engine.desc, "New", "") == result::ok);
    deliver_all(0);
    CHECK(std::strcmp(higher->engine.session_name, "New") == 0);

    (void)system_types(&b->engine);
    feed(b.get(), stranger_source, true, data_from(c_player, true));
    feed(b.get(), stranger_source, false, data_from(c_player, false));
    CHECK(b->engine.queue_count == 0);
    g_wire = nullptr;
}

// A machine whose address changes during a game is heard again once its old
// address has been silent for a while.
void a_machine_that_moves_is_heard_after_a_silence() {
    current_test = "a_machine_that_moves_is_heard_after_a_silence";
    Wire wire;
    g_wire = &wire;
    auto a = make_node(1, 2300, 141);
    auto b = make_node(2, 2301, 143);
    wire.nodes[0] = a.get();
    wire.nodes[1] = b.get();
    uint32_t a_player = 0, b_player = 0;
    CHECK(host_with_player(a.get(), session_flag::migrate_host, &a_player));
    CHECK(join_with_player(b.get(), &b_player));
    (void)system_types(&a->engine);
    const Bytes data = data_from(b_player, false);
    feed(a.get(), b->source, false, data, 1000);
    CHECK(heard_data(&a->engine, b_player) == 1);
    const Address moved{{10, 8, 8, 8}, 0};
    feed(a.get(), moved, false, data, 1000 + address_silence_ms - 1);
    CHECK(heard_data(&a->engine, b_player) == 0);
    feed(a.get(), moved, false, data, 1000 + address_silence_ms);
    CHECK(heard_data(&a->engine, b_player) == 1);
    // The old address is still the machine's.
    feed(a.get(), b->source, false, data, 1001 + address_silence_ms);
    feed(a.get(), moved, false, data, 1002 + address_silence_ms);
    CHECK(heard_data(&a->engine, b_player) == 1);
    g_wire = nullptr;
}

constexpr uint32_t control_mark = 0xfab; // the first 12 bits of a control message

/// Gives a host that has no player yet another session key, as a host of another version may choose it.
///
/// @param[in,out] e Hosting engine.
/// @param key The key.
void take_key(Engine* e, uint32_t key) {
    EnginePlayer& self = e->players[0];
    self.info.id ^= e->id_key ^ key;
    self.info.system_id = e->system_id = e->name_server_id = self.info.id;
    e->id_key = e->desc.reserved[0] = key;
}

/// Hosts from other copies of the game choose among all keys, and with one key in 4096 every
/// player id begins with the bits that mark a control message. What such players say in
/// datagrams is still heard.
void ids_that_look_like_control_messages_are_heard() {
    current_test = "ids_that_look_like_control_messages_are_heard";
    Wire wire;
    g_wire = &wire;
    auto a = make_node(1, 2300, 2517);
    auto b = make_node(2, 2301, 143);
    wire.nodes[0] = a.get();
    wire.nodes[1] = b.get();
    uint32_t a_player = 0, b_player = 0;
    SessionDesc desc{};
    std::memcpy(desc.application_guid, application_guid, 16);
    CHECK(engine_host(&a->engine, desc, "Game", "", 0) == result::ok);
    take_key(&a->engine, control_mark << 20 | 0x12345);
    CHECK(engine_create_player(&a->engine, "a", "a", nullptr, 0, 0, &a_player) == result::ok);
    CHECK(join_with_player(b.get(), &b_player));
    CHECK((a_player >> 20) == control_mark && (b_player >> 20) == control_mark);
    (void)system_types(&a->engine);
    (void)system_types(&b->engine);
    CHECK(say(a.get(), a_player, 0) && say(b.get(), b_player, 0));
    deliver_all(0);
    CHECK(heard_data(&b->engine, a_player) == 1);
    CHECK(heard_data(&a->engine, b_player) == 1);
    g_wire = nullptr;
}

// The first key this seed gives would make every id begin as a control message does, which
// older copies and the original mishear. The host takes the next one.
void a_host_chooses_no_ids_that_look_like_control_messages() {
    current_test = "a_host_chooses_no_ids_that_look_like_control_messages";
    Wire wire;
    g_wire = &wire;
    auto host = make_node(1, 2300, 2517);
    wire.nodes[0] = host.get();
    uint32_t player = 0;
    CHECK(host_with_player(host.get(), session_flag::migrate_host, &player));
    CHECK((player >> 20) != control_mark);
    CHECK((host->engine.system_id >> 20) != control_mark);
    CHECK(host->engine.desc.reserved[0] == host->engine.id_key);
    g_wire = nullptr;
}

// ---- machines that advertise their router ----

constexpr Address router_stream{{203, 0, 113, 5}, 21193};
constexpr Address router_datagram{{203, 0, 113, 5}, 21194};

/// Makes a machine that listens on ports 2300 and 2350 of its own network and advertises its router.
///
/// @param last_octet Last number of its own address, 10.0.0.x.
/// @param stream Stream endpoint it advertises.
/// @param datagram Datagram endpoint it advertises.
/// @param seed Engine seed.
/// @return The machine.
std::unique_ptr<Node> make_routed_node(
    uint8_t last_octet, const Address& stream, const Address& datagram, uint32_t seed
) {
    auto n = make_node(last_octet, stream.port, seed);
    n->engine.config.stream = stream;
    n->engine.config.datagram = datagram;
    n->listens_stream = Address{{10, 0, 0, last_octet}, 2300};
    n->listens_datagram = Address{{10, 0, 0, last_octet}, 2350};
    return n;
}

/// Tells where a machine places another one: what it tells others, and where it sends.
///
/// @param e Engine holding the players.
/// @param id The other machine's system player.
/// @param advertised_stream Stream endpoint expected in its entry.
/// @param advertised_datagram Datagram endpoint expected in its entry.
/// @param stream Endpoint streams are expected to go to.
/// @param datagram Endpoint datagrams are expected to go to.
/// @return True when all four match.
bool places(
    const Engine& e,
    uint32_t id,
    const Address& advertised_stream,
    const Address& advertised_datagram,
    const Address& stream,
    const Address& datagram
) {
    const EnginePlayer* p = engine_find_player(&e, id);
    return p != nullptr && same_endpoint(p->info.stream, advertised_stream) &&
           same_endpoint(p->info.datagram, advertised_datagram) &&
           same_endpoint(p->stream_route, stream) && same_endpoint(p->datagram_route, datagram);
}

// A host that advertises its router's address and port is joined at its own
// from the same network, and at the router's from outside. Another machine
// it lists stays where the list says.
void a_host_behind_the_same_router_is_joined_at_its_own_port() {
    current_test = "a_host_behind_the_same_router_is_joined_at_its_own_port";
    Wire wire;
    g_wire = &wire;
    auto host = make_routed_node(1, router_stream, router_datagram, 7);
    auto client = make_node(2, 2301, 9);
    auto other = make_node(4, 21195, 11);
    wire.nodes[0] = host.get();
    wire.nodes[1] = client.get();
    wire.nodes[3] = other.get();
    uint32_t host_player = 0, client_player = 0, other_system = 0;
    CHECK(host_with_player(host.get(), session_flag::migrate_host, &host_player));
    // 3.1c lists itself under the address its headers carry.
    for (auto& p : host->engine.players)
        if (p.used && p.info.has_addresses) {
            p.info.stream = router_stream;
            p.info.datagram = router_datagram;
        }
    // Another machine behind that router, which the host hears through it.
    const Address other_stream{{203, 0, 113, 5}, 21195};
    const Address other_datagram{{203, 0, 113, 5}, 21196};
    other->source = Address{{203, 0, 113, 5}, 0};
    other->engine.config.stream = other_stream;
    other->engine.config.datagram = other_datagram;
    CHECK(request_id(host.get(), other.get(), system_request, 0, &other_system) == result::ok);
    request_admission(host.get(), other.get(), other_system, 0);

    CHECK(join_with_player(client.get(), &client_player));
    CHECK(client->engine.session_count == 1);
    CHECK(same_endpoint(client->engine.sessions[0].host, host->listens_stream));
    CHECK(same_endpoint(client->engine.name_server, host->listens_stream));
    CHECK(places(
        client->engine,
        host->engine.system_id,
        router_stream,
        router_datagram,
        host->listens_stream,
        host->listens_datagram
    ));
    CHECK(places(
        client->engine, other_system, other_stream, other_datagram, other_stream, other_datagram
    ));
    for (uint32_t flags : {0u, send_guaranteed})
        CHECK(say(client.get(), client_player, flags));
    deliver_all(0);
    CHECK(heard_data(&host->engine, client_player) == 2);

    // Heard from the Internet, the router's port is the one to answer.
    host->source = Address{{203, 0, 113, 5}, 0};
    auto outsider = make_node(3, 2303, 13);
    wire.nodes[2] = outsider.get();
    CHECK(
        engine_enum_sessions(&outsider->engine, game_application(), router_stream.ip, 0) ==
        result::ok
    );
    deliver_all(0);
    CHECK(outsider->engine.session_count == 1);
    CHECK(same_endpoint(outsider->engine.sessions[0].host, router_stream));
    g_wire = nullptr;
}

// A host sends to a joiner on its own network there, and tells players on
// the Internet, whether they came before or after, what the joiner
// advertises: a port its router forwards unchanged, or one the router chose.
void a_joiner_behind_the_hosts_router_is_listed_as_it_advertises() {
    current_test = "a_joiner_behind_the_hosts_router_is_listed_as_it_advertises";
    for (const uint16_t port : {uint16_t{2300}, uint16_t{21193}}) {
        const Address stream{{203, 0, 113, 5}, port};
        const Address datagram{
            {203, 0, 113, 5}, static_cast<uint16_t>(port == 2300 ? 2350 : port + 1)
        };
        Wire wire;
        g_wire = &wire;
        auto host = make_node(1, 2302, 151);
        auto near = make_routed_node(2, stream, datagram, 153);
        auto before = make_node(3, 2303, 155);
        auto after = make_node(4, 2304, 157);
        before->source = Address{{198, 51, 100, 7}, 0};
        after->source = Address{{198, 51, 100, 8}, 0};
        wire.nodes[0] = host.get();
        wire.nodes[1] = near.get();
        wire.nodes[2] = before.get();
        wire.nodes[3] = after.get();
        uint32_t host_player = 0, before_player = 0, after_player = 0, id = 0;
        CHECK(host_with_player(host.get(), session_flag::migrate_host, &host_player));
        CHECK(join_with_player(before.get(), &before_player));

        CHECK(request_id(host.get(), near.get(), system_request, 0, &id) == result::ok);
        CHECK(same_endpoint(wire.sent.back().dest, near->listens_stream));
        const Bytes admission = built([&](uint8_t* out, std::size_t cap) {
            PlayerInfo player{};
            player.id = id;
            player.system_id = id;
            player.flags = player_flag::system_player;
            player.has_addresses = true;
            player.stream = stream;
            player.datagram = datagram;
            return encode_player_message(
                stream,
                command::add_forward_request,
                0,
                player,
                "",
                host->engine.desc.reserved[0],
                out,
                cap
            );
        });
        feed(host.get(), near->source, true, admission);
        CHECK(count_sent(command::super_enum_players_reply, near.get()) == 1);
        CHECK(same_endpoint(wire.sent.back().dest, near->listens_stream));
        deliver_all(0);
        CHECK(
            places(host->engine, id, stream, datagram, near->listens_stream, near->listens_datagram)
        );
        CHECK(places(before->engine, id, stream, datagram, stream, datagram));
        CHECK(join_with_player(after.get(), &after_player));
        CHECK(places(after->engine, id, stream, datagram, stream, datagram));

        // The host reaches the joiner on the local network, both ways of
        // sending, and what the joiner sends counts as hearing from it.
        for (const bool guaranteed : {false, true}) {
            wire.sent.clear();
            CHECK(say(host.get(), host_player, guaranteed ? send_guaranteed : 0));
            const Address& expected = guaranteed ? near->listens_stream : near->listens_datagram;
            CHECK(std::count_if(wire.sent.begin(), wire.sent.end(), [&](const auto& packet) {
                      return same_endpoint(packet.dest, expected);
                  }) == 1);
            for (const auto& packet : wire.sent)
                CHECK(!same_endpoint(packet.dest, guaranteed ? stream : datagram));
        }
        const uint32_t chatter = engine_find_player(&host->engine, id)->chatter_count;
        feed(host.get(), near->source, true, built([&](uint8_t* out, std::size_t cap) {
                 return encode_ping(stream, command::ping_reply, id, 0, out, cap);
             }));
        CHECK(engine_find_player(&host->engine, id)->chatter_count == chatter + 1);
        g_wire = nullptr;
    }
}

// Only a sender's own entry, in a message from a private address whose
// header names a public one, is reached at the address it came from. A port
// a machine can listen on is kept, any other gives way to the first of its
// range.
void an_announced_machine_is_reached_where_its_message_came_from() {
    current_test = "an_announced_machine_is_reached_where_its_message_came_from";

    struct Case {
        Address source;
        Address header;
        Address stream; ///< the entry's endpoints
        Address datagram;
        Address stream_route; ///< port 0 for the entry's own endpoints
        Address datagram_route;
    };

    constexpr Address none{};
    constexpr Address lan{{10, 0, 0, 1}, 0};
    constexpr Address lan_stream{{10, 0, 0, 1}, 2300};
    constexpr Address lan_datagram{{10, 0, 0, 1}, 2350};
    const auto at = [](uint8_t a, uint8_t b, uint8_t c, uint8_t d, uint16_t port) {
        return Address{{a, b, c, d}, port};
    };
    const auto from = [&](uint8_t a, uint8_t b, bool local) {
        return Case{
            at(a, b, 1, 20, 0),
            router_stream,
            router_stream,
            router_datagram,
            local ? at(a, b, 1, 20, 2300) : none,
            local ? at(a, b, 1, 20, 2350) : none
        };
    };
    const Case cases[] = {
        {lan, router_stream, router_stream, router_datagram, lan_stream, lan_datagram},
        // Ports in their ranges are kept, up to the last; the next is not.
        {lan,
         at(203, 0, 113, 5, 2305),
         at(203, 0, 113, 5, 2305),
         at(203, 0, 113, 5, 2355),
         at(10, 0, 0, 1, 2305),
         at(10, 0, 0, 1, 2355)},
        {lan,
         at(203, 0, 113, 5, 2400),
         at(203, 0, 113, 5, 2400),
         at(203, 0, 113, 5, 2400),
         at(10, 0, 0, 1, 2400),
         at(10, 0, 0, 1, 2400)},
        {lan,
         at(203, 0, 113, 5, 2401),
         at(203, 0, 113, 5, 2401),
         at(203, 0, 113, 5, 2401),
         lan_stream,
         lan_datagram},
        // A stream port is no datagram port.
        {lan,
         at(203, 0, 113, 5, 2310),
         at(203, 0, 113, 5, 2310),
         at(203, 0, 113, 5, 2311),
         at(10, 0, 0, 1, 2310),
         lan_datagram},
        // Another machine's entry: another port of the router, another address.
        {lan, router_stream, at(203, 0, 113, 5, 21195), at(203, 0, 113, 5, 21196), none, none},
        {lan, router_stream, at(198, 51, 100, 7, 21193), at(198, 51, 100, 7, 21194), none, none},
        // A header that names no router.
        {lan, lan_stream, lan_stream, lan_datagram, none, none},
        {lan,
         at(192, 168, 1, 20, 4000),
         at(192, 168, 1, 20, 4000),
         at(192, 168, 1, 20, 4001),
         none,
         none},
        {lan, at(127, 0, 0, 1, 4000), at(127, 0, 0, 1, 4000), at(127, 0, 0, 1, 4001), none, none},
        {lan,
         at(169, 254, 1, 20, 4000),
         at(169, 254, 1, 20, 4000),
         at(169, 254, 1, 20, 4001),
         none,
         none},
        // The private ranges and their neighbours.
        from(10, 255, true),
        from(172, 16, true),
        from(172, 31, true),
        from(192, 168, true),
        from(9, 255, false),
        from(11, 0, false),
        from(172, 15, false),
        from(172, 32, false),
        from(192, 167, false),
        from(192, 169, false),
    };
    Wire wire;
    g_wire = &wire;
    auto host = make_node(1, 2300, 161);
    auto client = make_node(2, 2301, 163);
    wire.nodes[0] = host.get();
    wire.nodes[1] = client.get();
    uint32_t host_player = 0, client_player = 0;
    CHECK(host_with_player(host.get(), session_flag::migrate_host, &host_player));
    CHECK(join_with_player(client.get(), &client_player));
    constexpr uint32_t announced = 0x7001;
    for (const Case& c : cases) {
        for (auto& p : client->engine.players) {
            if (p.used && p.info.id == announced)
                p = EnginePlayer{};
            // The announcement is taken only from a machine of the session.
            if (p.used && p.info.id == host->engine.system_id)
                p.stream_source = c.source;
        }
        feed(client.get(), c.source, true, built([&](uint8_t* out, std::size_t cap) {
                 PlayerInfo player{};
                 player.id = announced;
                 player.system_id = announced;
                 player.flags = player_flag::system_player;
                 player.has_addresses = true;
                 player.stream = c.stream;
                 player.datagram = c.datagram;
                 return encode_player_message(
                     c.header, command::create_player, 0, player, nullptr, 0, out, cap
                 );
             }));
        const bool local = c.stream_route.port != 0;
        const bool placed = places(
            client->engine,
            announced,
            c.stream,
            c.datagram,
            local ? c.stream_route : c.stream,
            local ? c.datagram_route : c.datagram
        );
        if (!placed)
            std::fprintf(stderr, "case %d\n", static_cast<int>(&c - cases));
        CHECK(placed);
    }

    // An entry without an address is the sender's when its port is.
    for (auto& p : client->engine.players)
        if (p.used && p.info.id == announced)
            p = EnginePlayer{};
    feed(client.get(), lan, true, built([&](uint8_t* out, std::size_t cap) {
             PlayerInfo player{};
             player.id = announced;
             player.system_id = announced;
             player.flags = player_flag::system_player;
             player.has_addresses = true;
             player.stream.port = router_stream.port;
             player.datagram.port = router_datagram.port;
             return encode_player_message(
                 router_stream, command::create_player, 0, player, nullptr, 0, out, cap
             );
         }));
    const EnginePlayer* unnamed = engine_find_player(&client->engine, announced);
    CHECK(unnamed != nullptr && same_endpoint(unnamed->stream_route, lan_stream));
    CHECK(unnamed != nullptr && same_endpoint(unnamed->datagram_route, lan_datagram));
    g_wire = nullptr;
}

// A host tells everybody the router's address of a machine behind its own
// router. Another machine there sends to the local one as soon as it hears
// from it, tells it of its own player again, and does not follow a third.
void a_listed_machine_behind_the_same_router_is_reached_once_it_speaks() {
    current_test = "a_listed_machine_behind_the_same_router_is_reached_once_it_speaks";
    Wire wire;
    g_wire = &wire;
    auto host = make_node(1, 2302, 171);
    auto client = make_node(2, 2301, 173);
    auto listed = make_routed_node(4, router_stream, router_datagram, 175);
    wire.nodes[0] = host.get();
    wire.nodes[1] = client.get();
    wire.nodes[2] = listed.get();
    uint32_t host_player = 0, client_player = 0;
    constexpr uint32_t id = 0x7001;
    CHECK(host_with_player(host.get(), session_flag::migrate_host, &host_player));
    CHECK(join_with_player(client.get(), &client_player));
    feed(client.get(), host->source, true, built([&](uint8_t* out, std::size_t cap) {
             PlayerInfo player{};
             player.id = id;
             player.system_id = id;
             player.flags = player_flag::system_player;
             player.has_addresses = true;
             player.stream = router_stream;
             player.datagram = router_datagram;
             return encode_player_message(
                 host->engine.config.stream, command::create_player, 0, player, nullptr, 0, out, cap
             );
         }));
    const auto reached_through_router = [&] {
        return places(
            client->engine, id, router_stream, router_datagram, router_stream, router_datagram
        );
    };
    const auto greeting_from = [&](const Address& header) {
        return built([&](uint8_t* out, std::size_t cap) {
            return encode_ping(header, command::ping_reply, id, 0, out, cap);
        });
    };
    CHECK(reached_through_router());
    // Another port of the router is another machine, and a datagram can come from anybody.
    feed(client.get(), listed->source, true, greeting_from(Address{{203, 0, 113, 5}, 21195}));
    feed(client.get(), listed->source, false, greeting_from(router_stream));
    CHECK(reached_through_router());

    wire.sent.clear();
    const auto reached_locally = [&] {
        return places(
            client->engine,
            id,
            router_stream,
            router_datagram,
            listed->listens_stream,
            listed->listens_datagram
        );
    };
    feed(client.get(), listed->source, true, greeting_from(router_stream));
    CHECK(reached_locally());
    CHECK(announced_player_to(listed.get(), client_player));
    CHECK(!wire.sent.empty() && same_endpoint(wire.sent.back().dest, listed->listens_stream));
    feed(client.get(), stranger_source, true, greeting_from(router_stream));
    CHECK(reached_locally());
    g_wire = nullptr;
}

// A machine that takes the host's place and advertises its router is sent
// to on the local network from then on.
void a_new_name_server_behind_the_same_router_is_reached_at_its_own_port() {
    current_test = "a_new_name_server_behind_the_same_router_is_reached_at_its_own_port";
    Wire wire;
    g_wire = &wire;
    auto host = make_node(1, 2302, 171);
    auto next = make_node(2, 2301, 173);
    auto client = make_node(3, 2303, 175);
    wire.nodes[0] = host.get();
    wire.nodes[1] = next.get();
    wire.nodes[2] = client.get();
    uint32_t host_player = 0, next_player = 0, client_player = 0;
    CHECK(host_with_player(host.get(), session_flag::migrate_host, &host_player));
    CHECK(join_with_player(next.get(), &next_player));
    CHECK(join_with_player(client.get(), &client_player));
    const uint32_t id = next->engine.system_id;
    feed(client.get(), next->source, true, built([&](uint8_t* out, std::size_t cap) {
             return encode_i_am_name_server(
                 router_stream,
                 client->engine.system_id,
                 id,
                 player_flag::system_player | player_flag::name_server | player_flag::in_group,
                 router_stream,
                 router_datagram,
                 out,
                 cap
             );
         }));
    const Address stream{{10, 0, 0, 2}, 2300};
    const Address datagram{{10, 0, 0, 2}, 2350};
    CHECK(client->engine.name_server_id == id);
    CHECK(same_endpoint(client->engine.name_server, stream));
    CHECK(places(client->engine, id, router_stream, router_datagram, stream, datagram));
    g_wire = nullptr;
}

// ---- limits ----

/// Announces a player, or a machine, that is not in the session.
///
/// @param to Machine told.
/// @param source Address the message arrives from.
/// @param id The player's id.
/// @param system Its machine; the same as id for a machine.
void announce(Node* to, const Address& source, uint32_t id, uint32_t system) {
    feed(to, source, true, built([&](uint8_t* out, std::size_t cap) {
             PlayerInfo player{};
             player.id = id;
             player.system_id = system;
             player.flags = id == system ? player_flag::system_player : 0;
             player.has_addresses = id == system;
             player.stream = Address{{10, 7, 7, 7}, 2300};
             player.datagram = Address{{10, 7, 7, 7}, 2350};
             return encode_player_message(
                 source, command::create_player, 0, player, nullptr, 0, out, cap
             );
         }));
    g_wire->in_flight.clear();
}

/// Counts the machines, this one among them, that an engine holds.
///
/// @param e Engine to search.
/// @return The count.
std::size_t machines_in(const Engine& e) {
    return static_cast<std::size_t>(
        std::count_if(std::begin(e.players), std::end(e.players), [](const EnginePlayer& p) {
            return p.used && (p.info.flags & player_flag::system_player) != 0;
        })
    );
}

// One address that is let in again and again and never brings a player does
// not take every place in the session.
void machines_without_players_leave_room_for_a_joiner() {
    current_test = "machines_without_players_leave_room_for_a_joiner";
    Wire wire;
    g_wire = &wire;
    auto host = make_node(1, 2300, 181);
    auto flooder = make_node(2, 2301, 183);
    auto joiner = make_node(3, 2302, 185);
    wire.nodes[0] = host.get();
    wire.nodes[1] = flooder.get();
    wire.nodes[2] = joiner.get();
    uint32_t host_player = 0, player = 0;
    CHECK(host_with_player(host.get(), session_flag::migrate_host, &host_player));
    for (std::size_t i = 0; i < 2 * max_players; ++i) {
        uint32_t id = 0;
        if (request_id(host.get(), flooder.get(), system_request, 0, &id) == result::ok)
            request_admission(host.get(), flooder.get(), id, 0);
    }
    CHECK(machines_in(host->engine) == 1 + max_other_machines);
    CHECK(join_with_player(joiner.get(), &player));
    CHECK(has_application_player(host->engine, player));
    g_wire = nullptr;
}

// A machine in the session cannot fill it by announcing machines and players
// that never asked the host, neither at the host nor at another machine.
void announcements_from_one_machine_leave_room_for_others() {
    current_test = "announcements_from_one_machine_leave_room_for_others";
    Wire wire;
    g_wire = &wire;
    auto host = make_node(1, 2300, 191);
    auto witness = make_node(2, 2301, 193);
    auto flooder = make_node(3, 2302, 195);
    auto joiner = make_node(4, 2303, 197);
    wire.nodes[0] = host.get();
    wire.nodes[1] = witness.get();
    wire.nodes[2] = flooder.get();
    wire.nodes[3] = joiner.get();
    uint32_t host_player = 0, witness_player = 0, flooder_player = 0, player = 0;
    CHECK(host_with_player(host.get(), session_flag::migrate_host, &host_player));
    CHECK(join_with_player(witness.get(), &witness_player));
    CHECK(join_with_player(flooder.get(), &flooder_player));
    const uint32_t flooding = flooder->engine.system_id;
    for (Node* to : {host.get(), witness.get()})
        for (uint32_t i = 0; i < 2 * max_players; ++i) {
            announce(to, flooder->source, 0x7000 + i, 0x7000 + i);
            announce(to, flooder->source, 0x7100 + i, flooding);
            announce(to, flooder->source, 0x7200 + i, 0x7300 + i);
        }
    CHECK(machines_in(host->engine) == 3);
    CHECK(engine_player_count(&host->engine) <= host->engine.desc.max_players);
    CHECK(machines_in(witness->engine) == 1 + max_other_machines);
    CHECK(engine_player_count(&witness->engine) <= max_application_players);

    // The host still lets a machine in, and tells the witness of it.
    CHECK(engine_enum_sessions(&joiner->engine, game_application(), everywhere, 0) == result::ok);
    deliver_all(0);
    // A room full of players is not listed; it is once the flooder's are out.
    CHECK(joiner->engine.session_count == 0);
    for (Node* to : {host.get(), witness.get()})
        for (uint32_t i = 0; i < 2 * max_players; ++i)
            if (engine_find_player(&to->engine, 0x7100 + i) != nullptr)
                feed(to, flooder->source, true, built([&](uint8_t* out, std::size_t cap) {
                         return encode_delete_player(
                             flooder->engine.config.stream, 0, 0x7100 + i, out, cap
                         );
                     }));
    CHECK(join_with_player(joiner.get(), &player));
    CHECK(has_application_player(host->engine, player));
    CHECK(engine_find_player(&witness->engine, joiner->engine.system_id) != nullptr);
    g_wire = nullptr;
}

// A caller that asks before it feeds a stream message loses none, and the
// session's own notices still find room. An empty queue takes any message.
void a_full_queue_asks_the_next_message_to_wait() {
    current_test = "a_full_queue_asks_the_next_message_to_wait";
    Wire wire;
    g_wire = &wire;
    auto host = make_node(1, 2300, 201);
    auto guest = make_node(2, 2301, 203);
    wire.nodes[0] = host.get();
    wire.nodes[1] = guest.get();
    uint32_t host_player = 0, guest_player = 0;
    CHECK(host_with_player(host.get(), session_flag::migrate_host, &host_player));
    CHECK(join_with_player(guest.get(), &guest_player));
    Engine* e = &host->engine;
    for (const std::size_t payload_size : {std::size_t{1}, std::size_t{1000}}) {
        (void)system_types(e);
        CHECK(engine_can_take_stream(e, max_message_bytes));
        CHECK(engine_can_take_datagram(e));
        const Bytes payload(payload_size, 0x02);
        const Bytes message = built([&](uint8_t* out, std::size_t cap) {
            return encode_stream_data(
                Address{}, guest_player, all_players_id, payload.data(), payload.size(), out, cap
            );
        });
        std::size_t fed = 0, before_datagrams_wait = 0;
        for (; fed <= receive_queue_entries && engine_can_take_stream(e, message.size()); ++fed) {
            before_datagrams_wait += engine_can_take_datagram(e) ? 1 : 0;
            feed(host.get(), guest->source, true, message);
        }
        CHECK(fed > receive_queue_entries / 16 && fed <= receive_queue_entries);
        CHECK(before_datagrams_wait < fed);
        CHECK(e->dropped_messages == 0);
        CHECK(heard_data(e, guest_player) == fed);
    }
    engine_close(&guest->engine);
    deliver_all(0);
    CHECK(system_types(e) == Types{destroyed});
    g_wire = nullptr;
}

// The address of a machine in the session, or asking to join, is told from a stranger's.
void a_machine_is_counted_at_its_address() {
    current_test = "a_machine_is_counted_at_its_address";
    Wire wire;
    g_wire = &wire;
    auto host = make_node(1, 2300, 211);
    auto guest = make_node(2, 2301, 213);
    auto asking = make_node(3, 2302, 215);
    wire.nodes[0] = host.get();
    wire.nodes[1] = guest.get();
    wire.nodes[2] = asking.get();
    uint32_t host_player = 0, guest_player = 0, id = 0;
    CHECK(host_with_player(host.get(), session_flag::migrate_host, &host_player));
    CHECK(engine_machines_at(&host->engine, guest->source) == 0);
    CHECK(join_with_player(guest.get(), &guest_player));
    CHECK(engine_machines_at(&host->engine, guest->source) == 1);
    CHECK(engine_machines_at(&guest->engine, host->source) == 1);
    for (int i = 0; i < 3; ++i)
        CHECK(request_id(host.get(), asking.get(), system_request, 0, &id) == result::ok);
    CHECK(engine_machines_at(&host->engine, asking->source) == 1);
    CHECK(engine_machines_at(&host->engine, stranger_source) == 0);
    g_wire = nullptr;
}

} // namespace

int main() {
    engine_rejects_wrong_password_and_full_sessions();
    join_and_description_messages_carry_what_the_game_sends();
    session_desc_changed_codec_round_trips_with_its_tail();
    join_reject_reasons_follow_the_packet_pump();
    host_leaves_and_the_lowest_system_player_takes_its_place();
    an_announcement_ahead_of_the_departure_is_taken();
    a_name_server_turns_away_a_rival();
    without_migration_the_session_is_lost_with_its_host();
    keep_alive_drops_a_machine_that_stops_answering();
    keep_alive_replaces_a_silent_name_server();
    an_awaited_name_server_that_never_answers_is_dropped();
    pings_from_strangers();
    player_name_and_data_changes_reach_the_other_machines();
    name_server_and_player_change_messages_round_trip();
    a_search_finds_only_a_game_under_its_application_guid();
    a_two_player_game_announces_the_joining_player_once();
    a_player_created_during_another_join_reaches_every_machine();
    a_flood_of_id_requests_leaves_room_for_a_joiner();
    unused_player_places_give_way_to_another_machine();
    one_machine_reserves_a_full_set_of_players();
    two_machines_behind_one_address_join_together();
    a_reservation_is_used_only_from_the_address_that_asked();
    a_stranger_is_not_obeyed();
    a_guest_that_disowns_the_host_leaves_alone();
    a_guest_disowns_the_host_only_for_itself();
    a_host_that_leaves_ends_the_room_for_its_guests();
    a_stranger_does_not_answer_a_join();
    machines_behind_one_router_play_from_unadvertised_addresses();
    a_machine_that_moves_is_heard_after_a_silence();
    ids_that_look_like_control_messages_are_heard();
    a_host_chooses_no_ids_that_look_like_control_messages();
    a_host_behind_the_same_router_is_joined_at_its_own_port();
    a_joiner_behind_the_hosts_router_is_listed_as_it_advertises();
    an_announced_machine_is_reached_where_its_message_came_from();
    a_new_name_server_behind_the_same_router_is_reached_at_its_own_port();
    a_listed_machine_behind_the_same_router_is_reached_once_it_speaks();
    machines_without_players_leave_room_for_a_joiner();
    announcements_from_one_machine_leave_room_for_others();
    a_full_queue_asks_the_next_message_to_wait();
    a_machine_is_counted_at_its_address();
    if (failures != 0) {
        std::fprintf(stderr, "%d failure(s)\n", failures);
        return 1;
    }
    std::puts("dplay protocol: all tests passed");
    return 0;
}
