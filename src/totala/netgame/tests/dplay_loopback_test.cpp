// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A host and a client on 127.0.0.1 enumerate, join, create
// players and exchange condenser frames carrying game records over real
// TCP and UDP sockets, driven through TA's session wrappers. Every message
// header carries its sender's address and stream port. A client that
// searches instead of naming an address finds a host on the same machine.
// When the host of three machines leaves, another takes its place and a
// fourth machine joins through it. A machine that leaves keeps its streams
// open after its departure, so the others read it before the connection ends.
// Strangers who hold every connection keep nobody out, and a machine that
// reads slowly loses no stream message, whoever sends the most.

#include "oa/netgame/frame.hpp"
#include "oa/netgame/records.hpp"
#include "oa/netgame/session.hpp"
#include "oa/netgame/socket/socket_host.hpp"
#include "oa/netgame/socket/stream_socket.hpp"
#include "oa/netgame/network.hpp"
#include "oa/base/text.hpp"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include <thread>
#include <vector>

using namespace oa::netgame;
namespace sock = oa::netgame::sock;
namespace ses = oa::netgame::session;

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

constexpr uint32_t wait_limit_ms = 5000;

constexpr std::size_t max_machines = 4;
sock::Host* g_hosts[max_machines]{};

// Every machine lives in this process, so every wait services them all.
void pump_both(void*, uint32_t wait_ms) {
    uint32_t count = 0;
    for (sock::Host* host : g_hosts)
        count += host != nullptr ? 1 : 0;
    for (sock::Host* host : g_hosts)
        if (host != nullptr)
            sock::host_pump(host, wait_ms / (count != 0 ? count : 1));
}

ses::Backend backend_for(sock::Host* host) {
    ses::Backend b = sock::host_session_backend(host);
    b.pump = pump_both;
    return b;
}

// The machines' shared clock: DirectPlay's windows and timeouts run on it in
// simulated time, which moves on whenever a pump finds nothing to read.
uint32_t g_now_ms = 0;
int64_t g_in_flight = 0; // bytes sent between the machines and not yet read

oa::netgame::sock::HostClock shared_clock() {
    oa::netgame::sock::HostClock clock;
    clock.now_ms = [](void*) { return g_now_ms; };
    clock.advance = [](void*, uint32_t ms) { g_now_ms += ms; };
    clock.in_flight = &g_in_flight;
    return clock;
}

uint32_t elapsed_since(std::chrono::steady_clock::time_point start) {
    return static_cast<uint32_t>(std::chrono::duration_cast<std::chrono::milliseconds>(
                                     std::chrono::steady_clock::now() - start
    )
                                     .count());
}

/// Tells whether the last control message an engine decoded is a command from an endpoint.
///
/// @param engine Engine that received the message.
/// @param command Command word expected.
/// @param sender Machine whose stream endpoint the header should carry.
/// @return True when the header names 127.0.0.1 and the sender's stream port.
bool last_heard(const dplay::Engine& engine, uint16_t command, const sock::Host& sender) {
    const auto& m = engine.message;
    const uint8_t loopback[4] = {127, 0, 0, 1};
    return m.command == command && std::memcmp(m.reply_to.ip, loopback, 4) == 0 &&
           m.reply_to.port == sender.engine.config.stream.port;
}

struct Received {
    uint32_t from{};
    uint32_t to{};
    std::vector<uint8_t> bytes;
};

// Next message through a transport, pumping both hosts until one arrives.
bool receive(const NetTransport& transport, Received* out) {
    const auto start = std::chrono::steady_clock::now();
    uint8_t buffer[0x10000];
    while (elapsed_since(start) < wait_limit_ms) {
        uint32_t size = sizeof buffer;
        const uint32_t r =
            transport.receive(transport.context, &out->from, &out->to, buffer, &size);
        if (r == transport_result::ok) {
            out->bytes.assign(buffer, buffer + size);
            return true;
        }
        pump_both(nullptr, 10);
    }
    return false;
}

bool receive_system(const NetTransport& transport, SystemMessageType type, Received* out) {
    while (receive(transport, out))
        if (out->from == system_message_sender_id && out->bytes.size() >= 4 &&
            load_u32(out->bytes.data()) == static_cast<uint32_t>(type))
            return true;
    return false;
}

struct FrameSender {
    const NetTransport* transport = nullptr;
    uint32_t flags = 0;
};

// Frame sink: condenser-wrap each frame and hand it to the transport.
void emit_frame(void* context, uint32_t from, uint32_t to, const uint8_t* frame, std::size_t size) {
    auto* sender = static_cast<FrameSender*>(context);
    const auto datagram = oa::netgame::network::encode_frame({frame, size});
    const uint32_t r = sender->transport->send(
        sender->transport->context,
        from,
        to,
        sender->flags,
        datagram.data(),
        static_cast<uint32_t>(datagram.size())
    );
    CHECK(r == transport_result::ok);
}

std::vector<uint8_t> chat_record(const char* text) {
    ChatRecord chat{};
    oa::base::text::copy_padded(chat.text, text, sizeof chat.text - 1);
    std::vector<uint8_t> bytes(record_length_table[static_cast<uint8_t>(RecordType::chat)]);
    std::size_t written = 0;
    CHECK(encode_record(chat, bytes.data(), bytes.size(), &written) == WireError::ok);
    return bytes;
}

std::vector<uint8_t> ping_record(uint32_t tick, uint32_t player) {
    PingRecord ping{};
    ping.origin_tick_count = tick;
    ping.origin_player_id = player;
    std::vector<uint8_t> bytes(record_length_table[static_cast<uint8_t>(RecordType::ping)]);
    std::size_t written = 0;
    CHECK(encode_record(ping, bytes.data(), bytes.size(), &written) == WireError::ok);
    return bytes;
}

// Send records as one frame through the frame layer and the condenser.
void send_records(
    const NetTransport& transport,
    bool guaranteed,
    uint32_t from,
    uint32_t to,
    const std::vector<std::vector<uint8_t>>& records
) {
    auto channel = std::make_unique<SendChannel>();
    send_channel_init(channel.get(), to, 1);
    FrameSender sender{&transport, guaranteed ? send_flag_guaranteed : 0u};
    const FrameSink sink{&sender, emit_frame};
    for (const auto& r : records)
        CHECK(
            send_channel_queue(channel.get(), from, r.data(), r.size(), 0, sink) == WireError::ok
        );
    CHECK(send_channel_flush(channel.get(), 1, true, sink));
}

// Receive one condenser frame and split it back into records.
std::vector<std::vector<uint8_t>>
receive_records(const NetTransport& transport, uint32_t expect_from, int32_t* sequence) {
    std::vector<std::vector<uint8_t>> out;
    Received message;
    while (receive(transport, &message) && message.from == system_message_sender_id) {
    }
    CHECK(message.from == expect_from);
    if (message.from != expect_from)
        return out;
    const auto frame = oa::netgame::network::decode_frame(message.bytes);
    CHECK(frame.size() >= frame_header_bytes);
    *sequence = static_cast<int32_t>(load_u32(frame.data()));
    auto receiver = std::make_unique<FrameReceiver>();
    auto records = std::make_unique<PeerRecords>();
    frame_receiver_init(receiver.get());
    peer_records_reset(records.get());
    FrameDeliveries deliveries{};
    CHECK(
        frame_receiver_accept(
            receiver.get(), message.from, message.to, frame.data(), frame.size(), &deliveries
        ) == WireError::ok
    );
    for (uint8_t i = 0; i < deliveries.count; ++i) {
        const FrameDelivery& d = deliveries.items[i];
        UnpackOutcome outcome{};
        CHECK(
            unpack_frame_records(
                records.get(), d.frame, d.size, 0, d.from_id, d.to_id, d.fresh, &outcome
            ) == WireError::ok
        );
    }
    const uint8_t* data = nullptr;
    uint16_t length = 0;
    while (pop_due_record(records.get(), 0, &data, &length))
        out.emplace_back(data, data + length);
    return out;
}

void native_host_and_client_play_over_loopback() {
    current_test = "native_host_and_client_play_over_loopback";
    auto host_machine = std::make_unique<sock::Host>();
    auto client_machine = std::make_unique<sock::Host>();
    g_hosts[0] = host_machine.get();
    g_hosts[1] = client_machine.get();

    sock::HostConfig config{};
    config.clock = shared_clock();
    const uint8_t loopback[4] = {127, 0, 0, 1};
    std::memcpy(config.bind_ip, loopback, 4);
    std::memcpy(config.enum_target, loopback, 4);
    config.stream_port_first = config.datagram_port_first = config.enum_port = 0;
    config.seed = 0x51;
    CHECK(sock::host_open(host_machine.get(), config));
    config.seed = 0x77;
    CHECK(sock::host_open(client_machine.get(), config));

    dplay::Guid app{};
    std::memcpy(app.bytes, application_guid, 16);
    auto host = std::make_unique<ses::Session>();
    auto client = std::make_unique<ses::Session>();
    ses::session_init_multiplay(host.get(), backend_for(host_machine.get()), app);
    ses::session_init_defaults(host.get());
    host->max_players = 4;
    ses::session_init_multiplay(client.get(), backend_for(client_machine.get()), app);
    ses::session_init_defaults(client.get());

    // Host creates the game and its player.
    CHECK(
        ses::session_create_game(
            host.get(), "Loopback Game", "", 0x0e010400, 0xd, 0x000a000a, 0x016701f4
        )
    );
    CHECK(host_machine->enum_port_bound != 0);
    client_machine->engine.config.enum_port = host_machine->enum_port_bound;
    uint32_t host_player = 0;
    CHECK(
        ses::session_add_player(
            host.get(), &host_player, "hoster", "hoster", "", 0, create_player_version_high
        )
    );

    // A search that does not wait: one request, then the answers as they come.
    ses::GameEntry games[ses::max_game_entries]{};
    CHECK(ses::session_list_games(client.get(), games, ses::max_game_entries) == 0);
    CHECK(ses::session_request_games(client.get()));
    int32_t listed = 0;
    for (int turn = 0; turn < 200 && listed == 0; ++turn) {
        listed = ses::session_list_games(client.get(), games, ses::max_game_entries);
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    CHECK(listed == 1);
    CHECK(std::strcmp(games[0].session_name, "Loopback Game") == 0);
    games[0] = {};

    // Client enumerates and joins.
    CHECK(ses::session_get_games(client.get(), games, ses::max_game_entries) == 1);
    CHECK(std::strcmp(games[0].session_name, "Loopback Game") == 0);
    CHECK(
        games[0].max_players == 4 && games[0].user[0] == 0x0e010400 &&
        games[0].user[3] == 0x016701f4
    );
    // Each header names the sender's address and stream port, never 0.0.0.0.
    CHECK(last_heard(host_machine->engine, dplay::command::enum_sessions, *client_machine));
    CHECK(last_heard(client_machine->engine, dplay::command::enum_sessions_reply, *host_machine));
    CHECK(ses::session_join_game(client.get(), games[0].instance));
    CHECK(last_heard(host_machine->engine, dplay::command::add_forward_request, *client_machine));
    // The join request ends with the session's first reserved dword.
    CHECK(host_machine->engine.message.tick == host_machine->engine.desc.reserved[0]);
    CHECK(
        last_heard(client_machine->engine, dplay::command::super_enum_players_reply, *host_machine)
    );
    CHECK(std::strcmp(client->session_name, "Loopback Game") == 0);
    CHECK(std::memcmp(client->desc.instance_guid, host->desc.instance_guid, 16) == 0);
    CHECK(!ses::session_password_required(client.get()));
    CHECK(client_machine->engine.name_server_id == host_machine->engine.system_id);
    CHECK(dplay::engine_find_player(&client_machine->engine, host_player) != nullptr);

    uint32_t client_player = 0;
    CHECK(
        ses::session_add_player(
            client.get(), &client_player, "joiner", "joiner", "TAG", 0, create_player_version_high
        )
    );
    CHECK(client_player != 0 && client_player != host_player);

    const NetTransport host_transport = ses::session_transport(host.get());
    const NetTransport client_transport = ses::session_transport(client.get());

    // The host sees the new player with the 21-byte join block.
    Received created;
    CHECK(receive_system(host_transport, SystemMessageType::player_created, &created));
    CHECK(created.to == host_player);
    dplay::CreatePlayerView view{};
    CHECK(dplay::decode_create_player_image(created.bytes.data(), created.bytes.size(), &view));
    CHECK(view.id == client_player && view.data_size == create_player_data_bytes);
    CHECK(view.short_name != nullptr && std::strcmp(view.short_name, "joiner") == 0);
    CHECK(
        ses::session_join_reject_reason(
            created.bytes.data(), created.bytes.size(), false, true, "tag"
        ) == 0
    );
    CHECK(
        ses::session_join_reject_reason(
            created.bytes.data(), created.bytes.size(), false, true, "nope"
        ) == 4
    );

    // Client -> all, guaranteed (stream): chat + ping in one condenser frame.
    const auto chat = chat_record("hello from the joiner");
    const auto ping = ping_record(1234, client_player);
    send_records(client_transport, true, client_player, broadcast_destination_id, {chat, ping});
    int32_t sequence = 0;
    auto records = receive_records(host_transport, client_player, &sequence);
    CHECK(sequence == first_broadcast_frame_sequence);
    CHECK(records.size() == 2 && records[0] == chat && records[1] == ping);
    ChatRecord decoded{};
    CHECK(
        records.size() == 2 &&
        decode_record(records[0].data(), records[0].size(), &decoded) == WireError::ok &&
        std::strcmp(decoded.text, "hello from the joiner") == 0
    );

    // Host -> client, unguaranteed (datagram), unicast.
    const auto reply = ping_record(5678, host_player);
    send_records(host_transport, false, host_player, client_player, {reply});
    records = receive_records(client_transport, host_player, &sequence);
    CHECK(sequence == unicast_frame_sequence);
    CHECK(records.size() == 1 && records[0] == reply);

    // A session description change reaches the client as 0x0104.
    host->desc.user[0] = 0x0e020400;
    CHECK(ses::session_update_game_info(host.get(), "Loopback Game") == dplay::result::ok);
    Received changed;
    CHECK(receive_system(client_transport, SystemMessageType::session_desc_changed, &changed));
    SessionDesc desc{};
    CHECK(
        changed.bytes.size() >= 4 + session_desc_bytes &&
        decode_session_desc(changed.bytes.data() + 4, session_desc_bytes, &desc) == WireError::ok
    );
    CHECK(desc.user[0] == 0x0e020400 && desc.current_players == 2 && desc.max_players == 4);

    // The client leaves; the host sees the player destroyed.
    CHECK(ses::session_quit_game(client.get()));
    Received destroyed;
    CHECK(receive_system(host_transport, SystemMessageType::player_destroyed, &destroyed));
    CHECK(destroyed.bytes.size() >= 12 && load_u32(destroyed.bytes.data() + 8) == client_player);
    CHECK(dplay::engine_player_count(&host_machine->engine) == 1);

    ses::session_uninit(host.get());
    ses::session_uninit(client.get());
    sock::host_close(host_machine.get());
    sock::host_close(client_machine.get());
    for (auto& machine_host : g_hosts)
        machine_host = nullptr;
}

// A client that searches (a blank address) finds a game hosted on the same
// machine. Both machines are bound to 127.0.0.1, so the search has no
// network to broadcast to and finds the host through its copy to 127.0.0.1.
void client_search_finds_host_on_this_machine() {
    current_test = "client_search_finds_host_on_this_machine";
    auto host_machine = std::make_unique<sock::Host>();
    auto client_machine = std::make_unique<sock::Host>();
    g_hosts[0] = host_machine.get();
    g_hosts[1] = client_machine.get();

    sock::HostConfig config{};
    config.clock = shared_clock();
    const uint8_t loopback[4] = {127, 0, 0, 1};
    std::memcpy(config.bind_ip, loopback, 4);
    std::memcpy(config.enum_target, loopback, 4);
    config.stream_port_first = config.datagram_port_first = config.enum_port = 0;
    config.seed = 0x53;
    CHECK(sock::host_open(host_machine.get(), config));
    std::memcpy(config.enum_target, sock::local_networks_ip, 4);
    config.seed = 0x79;
    CHECK(sock::host_open(client_machine.get(), config));

    dplay::Guid app{};
    std::memcpy(app.bytes, application_guid, 16);
    auto host = std::make_unique<ses::Session>();
    auto client = std::make_unique<ses::Session>();
    ses::session_init_multiplay(host.get(), backend_for(host_machine.get()), app);
    ses::session_init_defaults(host.get());
    ses::session_init_multiplay(client.get(), backend_for(client_machine.get()), app);
    ses::session_init_defaults(client.get());
    CHECK(std::memcmp(client->backend.enum_target, sock::local_networks_ip, 4) == 0);

    CHECK(ses::session_create_game(host.get(), "Search Game", "", 0, 0, 0, 0));
    CHECK(host_machine->enum_port_bound != 0);
    client_machine->engine.config.enum_port = host_machine->enum_port_bound;
    ses::GameEntry games[ses::max_game_entries]{};
    CHECK(ses::session_get_games(client.get(), games, ses::max_game_entries) == 1);
    CHECK(std::strcmp(games[0].session_name, "Search Game") == 0);
    CHECK(ses::session_join_game(client.get(), games[0].instance));

    ses::session_uninit(host.get());
    ses::session_uninit(client.get());
    sock::host_close(host_machine.get());
    sock::host_close(client_machine.get());
    for (auto& machine_host : g_hosts)
        machine_host = nullptr;
}

/// Pumps every machine until a condition holds or the wait limit passes.
///
/// @param done The condition.
/// @return True when the condition held in time.
template <typename Done>
bool pump_until(Done done) {
    const auto start = std::chrono::steady_clock::now();
    while (!done()) {
        if (elapsed_since(start) >= wait_limit_ms)
            return false;
        pump_both(nullptr, 10);
    }
    return true;
}

// Three machines on 127.0.0.1 play a game; the host leaves. The machine
// whose system player has the lower id takes the name server's place: its
// player hears 0x0101, the other machine takes it as the name server, it
// answers searches on an enumeration port of its own, and a fourth machine
// joins the game through it.
void host_leaves_and_another_machine_hosts_over_loopback() {
    current_test = "host_leaves_and_another_machine_hosts_over_loopback";
    std::unique_ptr<sock::Host> machines[max_machines];
    std::unique_ptr<ses::Session> sessions[max_machines];
    sock::HostConfig config{};
    config.clock = shared_clock();
    const uint8_t loopback[4] = {127, 0, 0, 1};
    std::memcpy(config.bind_ip, loopback, 4);
    std::memcpy(config.enum_target, loopback, 4);
    config.stream_port_first = config.datagram_port_first = config.enum_port = 0;
    dplay::Guid app{};
    std::memcpy(app.bytes, application_guid, 16);
    for (std::size_t i = 0; i < max_machines; ++i) {
        machines[i] = std::make_unique<sock::Host>();
        g_hosts[i] = machines[i].get();
        config.seed = static_cast<uint32_t>(0x61 + 2 * i);
        CHECK(sock::host_open(machines[i].get(), config));
        sessions[i] = std::make_unique<ses::Session>();
        ses::session_init_multiplay(sessions[i].get(), backend_for(machines[i].get()), app);
        ses::session_init_defaults(sessions[i].get());
    }
    uint32_t players[max_machines]{};
    CHECK(ses::session_create_game(sessions[0].get(), "Loopback Game", "", 0, 0, 0, 0));
    CHECK(
        ses::session_add_player(
            sessions[0].get(), &players[0], "hoster", "hoster", "", 0, create_player_version_high
        )
    );
    const auto join = [&](std::size_t i, uint16_t enum_port) {
        machines[i]->engine.config.enum_port = enum_port;
        ses::GameEntry games[ses::max_game_entries]{};
        CHECK(ses::session_get_games(sessions[i].get(), games, ses::max_game_entries) == 1);
        CHECK(std::strcmp(games[0].session_name, "Loopback Game") == 0);
        CHECK(ses::session_join_game(sessions[i].get(), games[0].instance));
        CHECK(
            ses::session_add_player(
                sessions[i].get(),
                &players[i],
                "joiner",
                "joiner",
                "",
                0,
                create_player_version_high
            )
        );
    };
    join(1, machines[0]->enum_port_bound);
    join(2, machines[0]->enum_port_bound);
    const std::size_t lower = machines[1]->engine.system_id < machines[2]->engine.system_id ? 1 : 2;
    const std::size_t higher = lower == 1 ? 2 : 1;
    const NetTransport lower_transport = ses::session_transport(sessions[lower].get());
    const NetTransport higher_transport = ses::session_transport(sessions[higher].get());

    CHECK(ses::session_quit_game(sessions[0].get()));
    Received message;
    CHECK(receive_system(lower_transport, SystemMessageType::host_changed, &message));
    CHECK(machines[lower]->engine.state == dplay::EngineState::open_host);
    CHECK(machines[lower]->enum_port_bound != 0);
    CHECK(pump_until([&] {
        return machines[higher]->engine.name_server_id == machines[lower]->engine.system_id;
    }));
    CHECK(receive_system(higher_transport, SystemMessageType::player_destroyed, &message));
    CHECK(message.bytes.size() >= 12 && load_u32(message.bytes.data() + 8) == players[0]);

    join(3, machines[lower]->enum_port_bound);
    CHECK(machines[3]->engine.name_server_id == machines[lower]->engine.system_id);
    // Both machines hear of the new player, among the players created
    // since they last read their messages.
    for (const NetTransport& transport : {lower_transport, higher_transport}) {
        bool heard = false;
        while (!heard && receive_system(transport, SystemMessageType::player_created, &message)) {
            dplay::CreatePlayerView view{};
            heard = dplay::decode_create_player_image(
                        message.bytes.data(), message.bytes.size(), &view
                    ) &&
                    view.id == players[3];
        }
        CHECK(heard);
    }
    CHECK(dplay::engine_find_player(&machines[higher]->engine, players[3]) != nullptr);

    for (std::size_t i = 0; i < max_machines; ++i) {
        ses::session_uninit(sessions[i].get());
        sock::host_close(machines[i].get());
    }
    for (auto& host : g_hosts)
        host = nullptr;
}

} // namespace

// Set while a closing machine lingers: at every step of the clock the
// machine that stays reads what has arrived, and must still have its
// connection from the leaving one.
sock::Host* g_staying = nullptr;
const sock::Connection* g_watched = nullptr;
bool g_ended_early = false;

// A 3.1c machine takes a departure only when it reads it before the
// connection ends. A client leaves and closes: its DeletePlayer messages go
// out on its stream to the host, and that stream stays open, the clock
// running, until close_linger_ms after them; then it ends.
void leaving_machine_keeps_its_streams_open_after_its_departure() {
    current_test = "leaving_machine_keeps_its_streams_open_after_its_departure";
    auto host_machine = std::make_unique<sock::Host>();
    auto client_machine = std::make_unique<sock::Host>();
    g_hosts[0] = host_machine.get();
    g_hosts[1] = client_machine.get();

    sock::HostConfig config{};
    config.clock = shared_clock();
    config.clock.advance = [](void*, uint32_t ms) {
        if (g_staying != nullptr) {
            sock::host_pump(g_staying, 0);
            if (g_watched->fd == sock::invalid_socket)
                g_ended_early = true;
        }
        g_now_ms += ms;
    };
    const uint8_t loopback[4] = {127, 0, 0, 1};
    std::memcpy(config.bind_ip, loopback, 4);
    std::memcpy(config.enum_target, loopback, 4);
    config.stream_port_first = config.datagram_port_first = config.enum_port = 0;
    config.seed = 0x15;
    CHECK(sock::host_open(host_machine.get(), config));
    config.seed = 0x16;
    CHECK(sock::host_open(client_machine.get(), config));

    dplay::Guid app{};
    std::memcpy(app.bytes, application_guid, 16);
    auto host = std::make_unique<ses::Session>();
    auto client = std::make_unique<ses::Session>();
    ses::session_init_multiplay(host.get(), backend_for(host_machine.get()), app);
    ses::session_init_defaults(host.get());
    ses::session_init_multiplay(client.get(), backend_for(client_machine.get()), app);
    ses::session_init_defaults(client.get());
    CHECK(ses::session_create_game(host.get(), "Linger", "", 0, 0xd, 0, 0));
    client_machine->engine.config.enum_port = host_machine->enum_port_bound;
    uint32_t host_player = 0;
    CHECK(
        ses::session_add_player(
            host.get(), &host_player, "hoster", "hoster", "", 0, create_player_version_high
        )
    );
    ses::GameEntry games[ses::max_game_entries]{};
    CHECK(ses::session_get_games(client.get(), games, ses::max_game_entries) == 1);
    CHECK(ses::session_join_game(client.get(), games[0].instance));
    uint32_t client_player = 0;
    CHECK(
        ses::session_add_player(
            client.get(), &client_player, "joiner", "joiner", "", 0, create_player_version_high
        )
    );
    const NetTransport host_transport = ses::session_transport(host.get());
    Received created;
    CHECK(receive_system(host_transport, SystemMessageType::player_created, &created));

    // The host's connection from the client: the one its stream arrives on.
    const sock::Connection* from_client = nullptr;
    for (const auto& c : host_machine->connections)
        if (c.fd != sock::invalid_socket && !c.outbound)
            from_client = &c;
    CHECK(from_client != nullptr);

    // The client leaves and closes at once, as a surrender does.
    CHECK(ses::session_quit_game(client.get()));
    ses::session_uninit(client.get());
    g_hosts[1] = nullptr;
    const uint32_t left_at = g_now_ms;
    g_staying = host_machine.get();
    g_watched = from_client;
    g_ended_early = false;
    sock::host_close(client_machine.get());
    g_staying = nullptr;
    g_watched = nullptr;
    CHECK(!g_ended_early);
    CHECK(g_now_ms - left_at >= sock::close_linger_ms);

    // The host reads the departure, then the end of the stream.
    Received destroyed;
    CHECK(receive_system(host_transport, SystemMessageType::player_destroyed, &destroyed));
    CHECK(destroyed.bytes.size() >= 12 && load_u32(destroyed.bytes.data() + 8) == client_player);
    CHECK(pump_until([&] {
        return from_client == nullptr || from_client->fd == sock::invalid_socket;
    }));

    ses::session_uninit(host.get());
    sock::host_close(host_machine.get());
    for (auto& machine_host : g_hosts)
        machine_host = nullptr;
}

/// A host and guests on 127.0.0.1, each with one player.
struct Room {
    std::vector<std::unique_ptr<sock::Host>> machines{};
    std::vector<std::unique_ptr<ses::Session>> sessions{};
    std::vector<uint32_t> players{};
    sock::HostConfig config{};

    /// Opens the host's game with its player.
    ///
    /// @param title The game's name.
    explicit Room(const char* title) {
        config.clock = shared_clock();
        const uint8_t loopback[4] = {127, 0, 0, 1};
        std::memcpy(config.bind_ip, loopback, 4);
        std::memcpy(config.enum_target, loopback, 4);
        config.stream_port_first = config.datagram_port_first = config.enum_port = 0;
        add_machine();
        CHECK(
            ses::session_create_game(
                sessions[0].get(), title, "", 0x0e010400, 0xd, 0x000a000a, 0x016701f4
            )
        );
        add_player(0, "host");
        config.enum_port = machines[0]->enum_port_bound;
    }

    Room(const Room&) = delete;
    Room& operator=(const Room&) = delete;

    ~Room() {
        for (std::size_t i = sessions.size(); i-- > 0;) {
            ses::session_uninit(sessions[i].get());
            sock::host_close(machines[i].get());
        }
        for (auto& machine : g_hosts)
            machine = nullptr;
    }

    void add_machine() {
        auto machine = std::make_unique<sock::Host>();
        config.seed = 0x301 + 2 * static_cast<uint32_t>(machines.size());
        CHECK(sock::host_open(machine.get(), config));
        dplay::Guid app{};
        std::memcpy(app.bytes, application_guid, 16);
        auto session = std::make_unique<ses::Session>();
        g_hosts[machines.size()] = machine.get();
        ses::session_init_multiplay(session.get(), backend_for(machine.get()), app);
        ses::session_init_defaults(session.get());
        machines.push_back(std::move(machine));
        sessions.push_back(std::move(session));
    }

    void add_player(std::size_t at, const char* name) {
        uint32_t id = 0;
        CHECK(
            ses::session_add_player(
                sessions[at].get(), &id, name, name, "", 0, create_player_version_high
            )
        );
        players.push_back(id);
    }

    /// Finds the game from another machine, joins it and adds a player.
    ///
    /// @param name The player's name.
    /// @return True when the machine is in the game.
    bool join(const char* name) {
        add_machine();
        const std::size_t at = machines.size() - 1;
        ses::GameEntry games[ses::max_game_entries]{};
        const bool joined =
            ses::session_get_games(sessions[at].get(), games, ses::max_game_entries) == 1 &&
            ses::session_join_game(sessions[at].get(), games[0].instance);
        if (joined)
            add_player(at, name);
        return joined;
    }
};

// Strangers open more connections than the host has and say nothing. A
// machine still joins, and its connections stay when more strangers come.
void strangers_on_every_connection_keep_nobody_out() {
    current_test = "strangers_on_every_connection_keep_nobody_out";
    Room room("Crowded");
    sock::Host& host = *room.machines[0];
    std::vector<intptr_t> strangers;
    const auto crowd = [&] {
        for (std::size_t i = 0; i < sock::max_connections + 4; ++i) {
            char error[160]{};
            dplay::Address to{{127, 0, 0, 1}, host.engine.config.stream.port};
            strangers.push_back(sock::stream_connect(to, error, sizeof error));
            CHECK(strangers.back() != sock::invalid_socket);
            for (int pumps = 0; pumps < 3; ++pumps)
                pump_both(nullptr, 1);
        }
    };
    crowd();
    std::size_t open = 0;
    for (const auto& c : host.connections)
        open += c.fd != sock::invalid_socket ? 1 : 0;
    CHECK(open == sock::max_connections);
    CHECK(room.join("joiner"));
    const NetTransport transport = ses::session_transport(room.sessions[0].get());
    Received message;
    CHECK(receive_system(transport, SystemMessageType::player_created, &message));
    for (auto& stranger : strangers)
        sock::stream_close(&stranger);
}

/// Sends numbered guaranteed messages to the host.
struct Talker {
    NetTransport transport{};
    uint32_t from{};
    uint32_t to{};
    uint32_t next{};

    /// @return False when the connection has no room for another message.
    bool say() {
        uint8_t bytes[400]{};
        std::memcpy(bytes, &next, sizeof next);
        if (transport.send(
                transport.context, from, to, send_flag_guaranteed, bytes, sizeof bytes
            ) != transport_result::ok)
            return false;
        ++next;
        return true;
    }
};

// A guest sends far more than the host's queue holds while the host reads
// one message at a time. Every message arrives, in order, and those of a
// quiet guest are not kept waiting behind them.
void a_flood_loses_nothing_and_keeps_nobody_waiting() {
    current_test = "a_flood_loses_nothing_and_keeps_nobody_waiting";
    constexpr uint32_t flood = 6000, quiet_words = 20;
    constexpr uint32_t longest_wait = 1000; // messages of the flood read before a quiet one
    constexpr uint32_t flood_limit_ms = 8 * wait_limit_ms; // a busy machine took over 20 s
    Room room("Flood");
    CHECK(room.join("loud") && room.join("quiet"));
    if (room.players.size() != 3)
        return;
    const auto talker = [&](std::size_t at) {
        return Talker{
            ses::session_transport(room.sessions[at].get()), room.players[at], room.players[0]
        };
    };
    Talker loud = talker(1), quiet = talker(2);
    // The host's machine goes on without its game reading anything.
    while (loud.next < flood / 3) {
        const uint32_t before = loud.next;
        while (loud.next < flood / 3 && loud.say()) {
        }
        for (int pumps = 0; pumps < 3; ++pumps)
            pump_both(nullptr, 1);
        if (loud.next == before)
            break;
    }
    const NetTransport host = ses::session_transport(room.sessions[0].get());
    uint32_t heard_loud = 0, heard_quiet = 0, since_quiet = 0, most_since = 0;
    bool in_order = true;
    const auto start = std::chrono::steady_clock::now();
    while ((heard_loud < flood || heard_quiet < quiet_words) &&
           elapsed_since(start) < flood_limit_ms) {
        while (loud.next < flood && loud.say()) {
        }
        if (quiet.next < quiet_words && quiet.next == heard_quiet && quiet.say())
            since_quiet = 0;
        pump_both(nullptr, 0);
        Received message;
        uint8_t buffer[1024];
        uint32_t size = sizeof buffer;
        if (host.receive(host.context, &message.from, &message.to, buffer, &size) !=
            transport_result::ok)
            continue;
        uint32_t number = 0;
        std::memcpy(&number, buffer, sizeof number);
        if (message.from == loud.from) {
            in_order = in_order && number == heard_loud++;
            if (quiet.next > heard_quiet)
                most_since = std::max(most_since, ++since_quiet);
        } else if (message.from == quiet.from) {
            in_order = in_order && number == heard_quiet++;
        }
    }
    CHECK(heard_loud == flood && heard_quiet == quiet_words);
    CHECK(in_order);
    CHECK(room.machines[0]->engine.dropped_messages == 0);
    if (most_since >= longest_wait)
        std::fprintf(stderr, "a quiet message waited behind %u\n", most_since);
    CHECK(most_since < longest_wait);
}

int main() {
    native_host_and_client_play_over_loopback();
    leaving_machine_keeps_its_streams_open_after_its_departure();
    client_search_finds_host_on_this_machine();
    host_leaves_and_another_machine_hosts_over_loopback();
    strangers_on_every_connection_keep_nobody_out();
    a_flood_loses_nothing_and_keeps_nobody_waiting();
    if (failures != 0) {
        std::fprintf(stderr, "%d failure(s)\n", failures);
        return 1;
    }
    std::puts("dplay loopback: all tests passed");
    return 0;
}
