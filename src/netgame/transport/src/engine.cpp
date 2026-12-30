// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/netgame/transport/dplay/engine.hpp"

#include <cstdint>
#include <cstring>

namespace oa::netgame::dplay {
namespace {

constexpr uint32_t request_flags_system = player_flag::system_player | player_flag::local;
constexpr uint32_t request_flags_player = player_flag::local;
constexpr uint32_t dpname_bytes = 0x10;

uint32_t next_random(Engine* e) {
    uint32_t x = e->rng != 0 ? e->rng : 0x9e3779b9u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    e->rng = x;
    return x;
}

/// Keeps names within both their field and the current game's limit.
template <std::size_t Size>
void copy_name(char (&out)[Size], const char* in, std::size_t limit = max_name_chars) {
    std::size_t n = 0;
    for (; in != nullptr && n < limit && n < Size - 1 && in[n] != '\0'; ++n)
        out[n] = in[n];
    out[n] = '\0';
}

bool is_open(const Engine* e) {
    return e->state == EngineState::open_host || e->state == EngineState::open_client;
}

bool is_system(const PlayerInfo& p) {
    return (p.flags & player_flag::system_player) != 0;
}

EnginePlayer* find_player(Engine* e, uint32_t id) {
    if (id == 0)
        return nullptr;
    for (auto& p : e->players)
        if (p.used && p.info.id == id)
            return &p;
    return nullptr;
}

EnginePlayer* free_slot(Engine* e) {
    for (auto& p : e->players)
        if (!p.used && !p.reserved)
            return &p;
    return nullptr;
}

uint32_t slot_id(const Engine* e, std::size_t slot) {
    return ((static_cast<uint32_t>(e->uniqueness[slot]) << 16) | static_cast<uint32_t>(slot)) ^
           e->id_key;
}

// Low 16 bits of an id once the key is removed: its slot in the issuing
// name server's table.
constexpr uint32_t id_slot_mask = 0xffff;

/// Returns the lowest slot no player's id holds, as the name server issues ids.
///
/// A machine that took the name server's place holds ids another name
/// server issued, in places of its own table that need not match their
/// slots, so slots are read from the ids themselves.
///
/// @param e Engine holding the players; its key is the session's.
/// @return The slot, or max_players when every slot is taken.
std::size_t free_id_slot(const Engine* e) {
    for (std::size_t slot = 0; slot < max_players; ++slot) {
        bool taken = false;
        for (const auto& p : e->players)
            taken = taken ||
                    ((p.used || p.reserved) && ((p.info.id ^ e->id_key) & id_slot_mask) == slot);
        if (!taken)
            return slot;
    }
    return max_players;
}

// Remote endpoint: a zero ip means "the machine this came from".
Address resolve(const Address& advertised, const Address& source) {
    Address a = advertised;
    if (address_ip_is_zero(a))
        std::memcpy(a.ip, source.ip, 4);
    return a;
}

/// Tells whether an address belongs to a home or office network (RFC 1918).
bool private_ip(const Address& a) {
    return a.ip[0] == 10 || (a.ip[0] == 172 && (a.ip[1] & 0xf0) == 16) ||
           (a.ip[0] == 192 && a.ip[1] == 168);
}

/// Tells whether a header names its sender as the Internet sees it although the message came over the
/// local network.
///
/// A 3.1c player's messages can name the address and port the machine has
/// on its router. Another machine on the same network may not reach it
/// there.
///
/// @param header Endpoint the message header names.
/// @param source Address the message arrived from.
/// @return True when the header's port is the router's, not the machine's.
bool names_router(const Address& header, const Address& source) {
    return private_ip(source) && !address_ip_is_zero(header) && !private_ip(header) &&
           header.ip[0] != 127 && !(header.ip[0] == 169 && header.ip[1] == 254);
}

/// Returns the port a machine listens on when a router's port may stand in its place.
///
/// @param port Port advertised.
/// @param first First port of DirectPlay's range, the one a machine takes when it is free.
/// @param last Last port of the range.
/// @return The port itself when a machine can listen on it, else first.
uint16_t local_port(uint16_t port, uint16_t first, uint16_t last) {
    return port >= first && port <= last ? port : first;
}

/// Returns where to answer the machine a message came from: the header's
/// port at the address the message arrived from, or the header's address
/// when the arrival address is unknown (0.0.0.0).
///
/// A port of the sender's router gives way to one the sender listens on;
/// see names_router and local_port.
///
/// The header carries the sender's own view of its address, which behind
/// address translation is one this machine cannot reach; the address a
/// message arrived from always can be.
///
/// @param header Endpoint the message header names.
/// @param source Address the message arrived from.
/// @return The endpoint to answer.
Address sender_endpoint(const Address& header, const Address& source) {
    Address a = header;
    if (!address_ip_is_zero(source))
        std::memcpy(a.ip, source.ip, 4);
    if (names_router(header, source))
        a.port = local_port(header.port, stream_port_first, stream_port_last);
    return a;
}

bool same_ip(const Address& a, const Address& b) {
    return std::memcmp(a.ip, b.ip, sizeof a.ip) == 0;
}

/// Tells whether a reservation may be used by the machine a message came from.
///
/// Only the address counts: a machine may use another port for each message.
///
/// @param p Reservation.
/// @param source Address the message arrived from.
/// @return True when the id was requested from there, or either address is unknown (0.0.0.0).
bool reserved_for_sender(const EnginePlayer& p, const Address& source) {
    return address_ip_is_zero(p.reserved_for) || address_ip_is_zero(source) ||
           same_ip(p.reserved_for, source);
}

/// Tells whether a player entry is the sender's own and names its router.
///
/// The entry is the sender's when it carries the header's port, at the
/// header's address or at none. Another machine's entry is not.
///
/// @param info Player entry read from the message.
/// @param header Endpoint the message header names.
/// @param source Address the message arrived from.
/// @return True when the sender is reached at source instead of where the entry says.
bool own_entry_names_router(const PlayerInfo& info, const Address& header, const Address& source) {
    return names_router(header, source) && info.stream.port == header.port &&
           (address_ip_is_zero(info.stream) || same_ip(info.stream, header));
}

/// Records where a machine says it is, and where this machine sends to it.
///
/// The two differ only for a machine on this one's network that names its
/// router. What it says is what other machines are told.
///
/// @param[in,out] player The machine's or the player's entry.
/// @param in Player entry read from the message; it has addresses.
/// @param header Endpoint the message header names.
/// @param source Address the message arrived from.
void set_endpoints(
    EnginePlayer& player, const PlayerInfo& in, const Address& header, const Address& source
) {
    player.info.stream = resolve(in.stream, source);
    player.info.datagram = resolve(in.datagram, source);
    player.stream_route = player.info.stream;
    player.datagram_route = player.info.datagram;
    if (!own_entry_names_router(in, header, source))
        return;
    std::memcpy(player.stream_route.ip, source.ip, sizeof source.ip);
    std::memcpy(player.datagram_route.ip, source.ip, sizeof source.ip);
    player.stream_route.port = local_port(in.stream.port, stream_port_first, stream_port_last);
    player.datagram_route.port =
        local_port(in.datagram.port, datagram_port_first, datagram_port_last);
}

Address own_stream(const Engine* e) {
    return e->config.stream;
}

// Stream endpoint of the machine owning player id.
bool player_route(const Engine* e, uint32_t id, const EnginePlayer** system) {
    const EnginePlayer* p = engine_find_player(e, id);
    if (p == nullptr)
        return false;
    if (!is_system(p->info)) {
        p = engine_find_player(e, p->info.system_id);
        if (p == nullptr)
            return false;
    }
    *system = p;
    return true;
}

// Byte offset of the IPv4 address inside the header's sockaddr.
constexpr std::size_t header_ip_offset = 8;

/// Writes this machine's address toward an endpoint into the header of scratch[0, size).
///
/// Only while the advertised address is 0.0.0.0 and the I/O finds one.
///
/// @param[in,out] e Engine whose scratch holds the message.
/// @param to Endpoint the message goes to.
/// @param size Message length in bytes.
void stamp_sender_address(Engine* e, const Address& to, std::size_t size) {
    if (size < header_ip_offset + 4 || !address_ip_is_zero(e->config.stream) ||
        e->io.local_address == nullptr)
        return;
    uint8_t ip[4]{};
    if (e->io.local_address(e->io.context, to, ip))
        std::memcpy(e->scratch + header_ip_offset, ip, 4);
}

bool send_stream(Engine* e, const Address& to, std::size_t size) {
    if (size == 0 || e->io.send_stream == nullptr)
        return false;
    stamp_sender_address(e, to, size);
    return e->io.send_stream(e->io.context, to, e->scratch, size);
}

// Send scratch[0, size) to every remote system player except `except`.
bool send_to_remote_systems(Engine* e, std::size_t size, uint32_t except) {
    bool ok = size != 0;
    for (const auto& p : e->players)
        if (p.used && !p.local && is_system(p.info) && p.info.id != except)
            ok = send_stream(e, p.stream_route, size) && ok;
    return ok;
}

bool queue_push(Engine* e, uint32_t from, uint32_t to, const uint8_t* data, std::size_t size) {
    if (e->queue_count == receive_queue_entries || size > receive_queue_bytes) {
        ++e->dropped_messages;
        return false;
    }
    if (receive_queue_bytes - e->bytes_end < size && e->bytes_start != 0) {
        const uint32_t shift = e->bytes_start;
        std::memmove(e->queue_bytes, e->queue_bytes + shift, e->bytes_end - shift);
        e->bytes_end -= shift;
        e->bytes_start = 0;
        for (uint32_t i = 0; i < e->queue_count; ++i)
            e->queue[(e->queue_head + i) % receive_queue_entries].offset -= shift;
    }
    if (receive_queue_bytes - e->bytes_end < size) {
        ++e->dropped_messages;
        return false;
    }
    auto& q = e->queue[(e->queue_head + e->queue_count) % receive_queue_entries];
    q = QueuedMessage{from, to, e->bytes_end, static_cast<uint32_t>(size)};
    if (size != 0)
        std::memcpy(e->queue_bytes + e->bytes_end, data, size);
    e->bytes_end += static_cast<uint32_t>(size);
    ++e->queue_count;
    return true;
}

// Deliver to every local non-system player except `except`, or once to 0
// when there is none (system messages before a player exists).
void deliver_local(
    Engine* e,
    uint32_t from,
    uint32_t except,
    const uint8_t* data,
    std::size_t size,
    bool fallback_to_zero
) {
    bool any = false;
    for (const auto& p : e->players)
        if (p.used && p.local && !is_system(p.info) && p.info.id != except) {
            (void)queue_push(e, from, p.info.id, data, size);
            any = true;
        }
    if (!any && fallback_to_zero)
        (void)queue_push(e, from, 0, data, size);
}

// Appends a NUL-terminated string to an image and returns its offset.
uint32_t image_string(uint8_t* image, std::size_t* at, const char* s) {
    const uint32_t offset = static_cast<uint32_t>(*at);
    const std::size_t n = std::strlen(s) + 1;
    std::memcpy(image + *at, s, n);
    *at += n;
    return offset;
}

void image_name(uint8_t* image, std::size_t name_at, std::size_t* at, const PlayerInfo& p) {
    store_u32(image + name_at, dpname_bytes);
    store_u32(
        image + name_at + system_message::name_short,
        p.has_short_name ? image_string(image, at, p.short_name) : 0
    );
    store_u32(
        image + name_at + system_message::name_long,
        p.has_long_name ? image_string(image, at, p.long_name) : 0
    );
}

void post_create_player(Engine* e, const PlayerInfo& p) {
    uint8_t
        image[system_message::create_bytes + max_player_data_bytes + 2 * (max_name_chars + 1)]{};
    std::size_t at = system_message::create_bytes;
    store_u32(image, static_cast<uint32_t>(SystemMessageType::player_created));
    store_u32(image + 4, system_message::player_type_player);
    store_u32(image + system_message::create_id, p.id);
    store_u32(image + system_message::create_current_players, e->desc.current_players);
    if (p.data_size != 0) {
        store_u32(image + system_message::create_data, static_cast<uint32_t>(at));
        std::memcpy(image + at, p.data, p.data_size);
        at += p.data_size;
    }
    store_u32(image + system_message::create_data_size, p.data_size);
    image_name(image, system_message::create_name, &at, p);
    store_u32(image + system_message::create_name + dpname_bytes, p.parent_id);
    deliver_local(e, system_message_sender_id, 0, image, at, true);
}

void post_destroy_player(Engine* e, const PlayerInfo& p) {
    uint8_t
        image[system_message::destroy_bytes + max_player_data_bytes + 2 * (max_name_chars + 1)]{};
    std::size_t at = system_message::destroy_bytes;
    store_u32(image, static_cast<uint32_t>(SystemMessageType::player_destroyed));
    store_u32(image + 4, system_message::player_type_player);
    store_u32(image + system_message::destroy_id, p.id);
    if (p.data_size != 0) {
        store_u32(image + system_message::destroy_remote_data, static_cast<uint32_t>(at));
        std::memcpy(image + at, p.data, p.data_size);
        at += p.data_size;
    }
    store_u32(image + system_message::destroy_remote_data_size, p.data_size);
    image_name(image, system_message::destroy_name, &at, p);
    store_u32(image + system_message::destroy_name + dpname_bytes, p.parent_id);
    deliver_local(e, system_message_sender_id, 0, image, at, true);
}

void post_session_desc(Engine* e) {
    uint8_t image
        [system_message::session_desc_image_bytes + sizeof e->session_name + sizeof e->password]{};
    std::size_t at = system_message::session_desc_image_bytes;
    SessionDesc d = e->desc;
    d.name_pointer = image_string(image, &at, e->session_name);
    d.password_pointer = image_string(image, &at, e->password);
    store_u32(image, static_cast<uint32_t>(SystemMessageType::session_desc_changed));
    (void)encode_session_desc(d, image + system_message::session_desc, session_desc_bytes);
    deliver_local(e, system_message_sender_id, 0, image, at, true);
}

void post_session_lost(Engine* e) {
    uint8_t image[4]{};
    store_u32(image, static_cast<uint32_t>(SystemMessageType::session_lost));
    deliver_local(e, system_message_sender_id, 0, image, sizeof image, true);
}

/// Tells this machine's players that it has become the session's name server.
///
/// @param[in,out] e Engine whose queue takes the message.
void post_host(Engine* e) {
    uint8_t image[system_message::host_bytes]{};
    store_u32(image, static_cast<uint32_t>(SystemMessageType::host_changed));
    deliver_local(e, system_message_sender_id, 0, image, sizeof image, true);
}

/// Tells this machine's players that a player's data changed, with the new data.
///
/// @param[in,out] e Engine whose queue takes the message.
/// @param p The player, holding its new data.
void post_player_data(Engine* e, const PlayerInfo& p) {
    uint8_t image[system_message::player_data_bytes + max_player_data_bytes]{};
    std::size_t at = system_message::player_data_bytes;
    store_u32(image, static_cast<uint32_t>(SystemMessageType::player_data_changed));
    store_u32(image + 4, system_message::player_type_player);
    store_u32(image + system_message::player_data_id, p.id);
    if (p.data_size != 0) {
        store_u32(image + system_message::player_data_data, static_cast<uint32_t>(at));
        std::memcpy(image + at, p.data, p.data_size);
        at += p.data_size;
    }
    store_u32(image + system_message::player_data_size, p.data_size);
    deliver_local(e, system_message_sender_id, 0, image, at, true);
}

/// Tells this machine's players that a player's name changed, with the new names.
///
/// @param[in,out] e Engine whose queue takes the message.
/// @param p The player, holding its new names.
void post_player_name(Engine* e, const PlayerInfo& p) {
    uint8_t image[system_message::player_name_bytes + 2 * (max_name_chars + 1)]{};
    std::size_t at = system_message::player_name_bytes;
    store_u32(image, static_cast<uint32_t>(SystemMessageType::player_name_changed));
    store_u32(image + 4, system_message::player_type_player);
    store_u32(image + system_message::player_name_id, p.id);
    image_name(image, system_message::player_name_name, &at, p);
    deliver_local(e, system_message_sender_id, 0, image, at, true);
}

SessionDesc wire_desc(const Engine* e) {
    SessionDesc d = e->desc;
    d.name_pointer = 0;
    d.password_pointer = 0;
    return d;
}

PlayerInfo wire_player(const EnginePlayer& p, bool roster) {
    PlayerInfo info = p.info;
    if (p.local)
        info.flags |= player_flag::local;
    if (roster)
        info.flags |= player_flag::in_group;
    return info;
}

/// Makes this machine the session's name server and tells the others.
///
/// The machine keeps the session's key, issues ids from the lowest slot no
/// player holds, answers enumeration requests and requests to join, sends
/// each other machine the announcement, and tells its own players with the
/// 0x0101 system message.
///
/// @param[in,out] e Open client engine.
void become_name_server(Engine* e) {
    e->state = EngineState::open_host;
    e->awaiting_name_server = false;
    e->name_server_id = e->system_id;
    e->id_key = e->desc.reserved[0];
    for (auto& u : e->uniqueness)
        u = 1;
    EnginePlayer* self = find_player(e, e->system_id);
    if (self == nullptr)
        return;
    self->info.flags |= player_flag::name_server;
    e->name_server = own_stream(e);
    if (e->io.listen_enumeration != nullptr)
        (void)e->io.listen_enumeration(e->io.context);
    const uint32_t flags =
        player_flag::system_player | player_flag::name_server | player_flag::in_group;
    for (const auto& p : e->players) {
        if (!p.used || p.local || !is_system(p.info))
            continue;
        const std::size_t n = encode_i_am_name_server(
            own_stream(e),
            p.info.id,
            e->system_id,
            flags,
            self->info.stream,
            self->info.datagram,
            e->scratch,
            sizeof e->scratch
        );
        (void)send_stream(e, p.stream_route, n);
    }
    post_host(e);
}

/// Follows the departure of the name server, or of any machine while a new name server is awaited.
///
/// Without the migrate-host flag the session is lost. With it, the machine
/// whose system player has the lowest id takes the name server's place:
/// this machine when that player is its own, else it awaits the other
/// machine's announcement.
///
/// @param[in,out] e Open client engine.
void name_server_left(Engine* e) {
    if ((e->desc.flags & session_flag::migrate_host) == 0) {
        if (!e->session_lost) {
            e->session_lost = true;
            post_session_lost(e);
        }
        return;
    }
    e->name_server_id = 0;
    const EnginePlayer* lowest = nullptr;
    for (const auto& p : e->players)
        if (p.used && is_system(p.info) && (lowest == nullptr || p.info.id < lowest->info.id))
            lowest = &p;
    if (lowest != nullptr && lowest->local)
        become_name_server(e);
    else
        e->awaiting_name_server = true;
}

// Remove a remote player; a system player takes its players with it.
void remove_player(Engine* e, EnginePlayer* p) {
    if (is_system(p->info)) {
        const uint32_t system = p->info.id;
        for (auto& child : e->players)
            if (child.used && !is_system(child.info) && child.info.system_id == system)
                remove_player(e, &child);
        const bool was_name_server = system == e->name_server_id;
        *p = EnginePlayer{};
        if (e->state == EngineState::open_client && !e->session_lost &&
            (was_name_server || e->awaiting_name_server))
            name_server_left(e);
        return;
    }
    const PlayerInfo info = p->info;
    *p = EnginePlayer{};
    if (e->desc.current_players != 0)
        --e->desc.current_players;
    post_destroy_player(e, info);
}

// header: endpoint the header of the message that lists the player names.
// announce: post the player-created system message (not for the roster a
// joiner receives, which the game reads by enumerating players).
EnginePlayer* add_remote_player(
    Engine* e, const PlayerInfo& in, const Address& header, const Address& source, bool announce
) {
    EnginePlayer* p = find_player(e, in.id);
    if (p != nullptr)
        return p;
    // The host may hold this id as its own reservation.
    for (auto& slot : e->players)
        if (slot.reserved && slot.info.id == in.id)
            p = &slot;
    if (p == nullptr)
        p = free_slot(e);
    if (p == nullptr)
        return nullptr;
    *p = EnginePlayer{};
    p->used = true;
    p->info = in;
    p->info.flags &= ~player_flag::local;
    if (is_system(in))
        p->info.system_id = in.id;
    if (in.has_addresses)
        set_endpoints(*p, in, header, source);
    if (!is_system(in)) {
        ++e->desc.current_players;
        if (announce)
            post_create_player(e, p->info);
    }
    return p;
}

EnginePlayer* add_local_player(
    Engine* e, EnginePlayer* slot, uint32_t id, uint32_t flags, const PlayerInfo& shape
) {
    *slot = EnginePlayer{};
    slot->used = true;
    slot->local = true;
    slot->info = shape;
    slot->info.id = id;
    slot->info.flags = flags;
    slot->info.version = protocol_version;
    slot->info.system_id = (flags & player_flag::system_player) != 0 ? id : e->system_id;
    slot->info.has_addresses = true;
    slot->info.stream = e->config.stream;
    slot->info.datagram = e->config.datagram;
    std::memset(slot->info.stream.ip, 0, 4);
    std::memset(slot->info.datagram.ip, 0, 4);
    return slot;
}

void announce_player(Engine* e, const EnginePlayer& p, uint32_t except) {
    const std::size_t n = encode_player_message(
        own_stream(e),
        command::create_player,
        0,
        wire_player(p, false),
        nullptr,
        0,
        e->scratch,
        sizeof e->scratch
    );
    (void)send_to_remote_systems(e, n, except);
}

/// Sends this machine's own players straight to a machine it has just met.
///
/// A player is announced only to the machines known when it is created, and
/// the list a new machine receives is the list as the host had it when that
/// machine was admitted. A player created in between is on neither, so each
/// of this machine's own players is sent straight to the new machine, as the
/// same announcement a machine sends when it creates a player. A machine
/// that already has the player keeps the one it has.
///
/// @param[in,out] e Engine sending.
/// @param to Where this machine sends streams to the new one.
/// @quirk The announcement is the one the game's own players already
///     exchange. A separate verification of a recent player belongs to a
///     later version of the session protocol, and a peer from the game
///     would not take it.
void send_local_application_players(Engine* e, const Address& to) {
    if (to.port == 0)
        return;
    for (const auto& player : e->players) {
        if (!player.used || !player.local || is_system(player.info))
            continue;
        const std::size_t n = encode_player_message(
            own_stream(e),
            command::create_player,
            0,
            wire_player(player, false),
            nullptr,
            0,
            e->scratch,
            sizeof e->scratch
        );
        (void)send_stream(e, to, n);
    }
}

uint32_t app_player_load(const Engine* e) {
    uint32_t n = 0;
    for (const auto& p : e->players)
        if ((p.used || p.reserved) && !is_system(p.info))
            ++n;
    return n;
}

void finish_request(Engine* e, uint32_t result, uint32_t id) {
    e->request_pending = false;
    e->request_result = result;
    e->request_id = id;
}

void fail_join(Engine* e, uint32_t result) {
    finish_request(e, result, 0);
    e->joined_roster_pending = false;
    for (auto& p : e->players)
        p = EnginePlayer{};
    e->state = EngineState::idle;
}

/// Finds the way to a machine on this one's network that the name server listed at its router's address.
///
/// This machine may not reach it there. Its own messages come over the local
/// network and name the listed endpoint, so it is answered where they come
/// from. This machine's players, announced to the router until now, are
/// announced to it again.
///
/// @param[in,out] e Engine holding the players.
/// @param header Endpoint the header of a stream message names.
/// @param source Address the message arrived from.
void learn_local_route(Engine* e, const Address& header, const Address& source) {
    if (!is_open(e) || !names_router(header, source))
        return;
    for (auto& p : e->players) {
        if (!p.used || p.local || !is_system(p.info) || !address_equal(p.info.stream, header) ||
            same_ip(p.stream_route, source) ||
            !(address_ip_is_zero(p.stream_source) || same_ip(p.stream_source, source)))
            continue;
        const PlayerInfo listed = p.info;
        set_endpoints(p, listed, header, source);
        p.stream_source = source;
        send_local_application_players(e, p.stream_route);
    }
}

/// Records that a machine was heard from: its ping count restarts.
///
/// @param[in,out] system The machine's system player.
void heard_from(EnginePlayer* system) {
    if (system->chatter_count != UINT32_MAX)
        ++system->chatter_count;
    system->unanswered_pings = 0;
}

/// Records that the machine at a stream endpoint was heard from.
///
/// @param[in,out] e Engine holding the players.
/// @param endpoint The endpoint the message's sender answers at.
void heard_from_endpoint(Engine* e, const Address& endpoint) {
    for (auto& p : e->players)
        if (p.used && !p.local && is_system(p.info) && address_equal(p.stream_route, endpoint))
            heard_from(&p);
}

/// Records that the machine of a player was heard from.
///
/// @param[in,out] e Engine holding the players.
/// @param id Player id; an unknown or local player is ignored.
void heard_from_player(Engine* e, uint32_t id) {
    EnginePlayer* p = find_player(e, id);
    if (p != nullptr && !is_system(p->info))
        p = find_player(e, p->info.system_id);
    if (p != nullptr && !p->local)
        heard_from(p);
}

/// Leaves the session as the name server's rejection asks: every other machine is forgotten and this machine's
/// players are told the session was lost.
///
/// @param[in,out] e Open client engine.
void lose_session(Engine* e) {
    for (auto& p : e->players)
        if (p.used && !p.local)
            p = EnginePlayer{};
    e->name_server_id = 0;
    e->awaiting_name_server = false;
    e->session_lost = true;
    post_session_lost(e);
}

/// Tells the machine a message came from that it is not in the session.
///
/// @param[in,out] e Engine answering.
/// @param m The message.
/// @param source Address the message arrived from.
void send_you_are_dead(Engine* e, const Message& m, const Address& source) {
    const std::size_t n = encode_you_are_dead(own_stream(e), e->scratch, sizeof e->scratch);
    (void)send_stream(e, sender_endpoint(m.reply_to, source), n);
}

/// Runs the ping timer; see engine_poll.
///
/// @param[in,out] e Engine to update.
/// @param now Current time in milliseconds.
void run_ping_timer(Engine* e, uint32_t now) {
    const bool keep_alive = (e->desc.flags & session_flag::keep_alive) != 0;
    if (!is_open(e) || e->session_lost || (!keep_alive && !e->awaiting_name_server)) {
        e->ping_timer_running = false;
        return;
    }
    // The timer starting counts as it elapsing: what was heard before is
    // forgotten.
    if (!e->ping_timer_running) {
        e->ping_timer_running = true;
        e->ping_due_at = now + ping_period_ms;
        for (auto& p : e->players)
            p.chatter_count = 0;
        return;
    }
    if (static_cast<int32_t>(now - e->ping_due_at) < 0)
        return;
    e->ping_due_at = now + ping_period_ms;
    const bool watch_everyone = e->state == EngineState::open_host || e->awaiting_name_server;
    uint32_t silent[max_players]{};
    std::size_t silent_count = 0;
    for (auto& p : e->players) {
        if (!p.used || p.local || !is_system(p.info))
            continue;
        const bool heard = p.chatter_count != 0;
        p.chatter_count = 0;
        if (heard || (!watch_everyone && p.info.id != e->name_server_id))
            continue;
        if (p.unanswered_pings >= max_unanswered_pings) {
            silent[silent_count++] = p.info.id;
            continue;
        }
        ++p.unanswered_pings;
        const std::size_t n = encode_ping(
            own_stream(e), command::ping, e->system_id, now, e->scratch, sizeof e->scratch
        );
        (void)send_stream(e, p.stream_route, n);
    }
    // Dropping a machine can change the name server, and with it who is
    // watched, so the drops follow the scan.
    for (std::size_t i = 0; i < silent_count; ++i)
        if (EnginePlayer* p = find_player(e, silent[i]); p != nullptr)
            remove_player(e, p);
}

// ---- who may send what ----

/// Returns the entry that keeps a player's machine: its system player, or the player itself while that
/// system player is unknown.
///
/// @param[in,out] e Engine holding the players.
/// @param p The player.
/// @return The entry.
EnginePlayer* machine_of(Engine* e, EnginePlayer* p) {
    if (is_system(p->info))
        return p;
    EnginePlayer* system = find_player(e, p->info.system_id);
    return system != nullptr ? system : p;
}

/// Tells whether an address is one a machine is known by: one it advertises, one it is reached at, or the one
/// its streams arrive from.
///
/// @param machine The machine's entry.
/// @param source Address a message arrived from; 0.0.0.0, an unknown one, passes.
/// @return True when it is.
bool known_address(const EnginePlayer& machine, const Address& source) {
    return address_ip_is_zero(source) || same_ip(source, machine.stream_source) ||
           same_ip(source, machine.info.stream) || same_ip(source, machine.info.datagram) ||
           same_ip(source, machine.stream_route) || same_ip(source, machine.datagram_route);
}

/// Tells whether an address is a known one of any other machine in the session.
///
/// @param e Engine holding the players.
/// @param source Address a message arrived from.
/// @return True when it is.
bool from_session_machine(const Engine* e, const Address& source) {
    for (const auto& p : e->players)
        if (p.used && !p.local && is_system(p.info) && known_address(p, source))
            return true;
    return false;
}

/// Tells whether a message comes from the name server's machine.
///
/// While joining, that is the machine asked to join. While no name server is
/// known, any other machine of the session may be the next one.
///
/// @param[in,out] e Engine holding the players.
/// @param source Address the message arrived from.
/// @return True when it does; false on the name server itself.
bool from_name_server(Engine* e, const Address& source) {
    if (e->state == EngineState::joining)
        return address_ip_is_zero(source) || address_ip_is_zero(e->name_server) ||
               same_ip(source, e->name_server);
    const EnginePlayer* server = find_player(e, e->name_server_id);
    if (server == nullptr)
        return from_session_machine(e, source);
    return !server->local && known_address(*server, source);
}

/// Records the address a machine used in the join exchange as its own.
///
/// @param[in,out] machine The machine's system player, or null for none.
/// @param source Address its message arrived from.
/// @param now Current time in milliseconds.
void meet_machine(EnginePlayer* machine, const Address& source, uint32_t now) {
    if (machine == nullptr || machine->local || address_ip_is_zero(source))
        return;
    machine->stream_source = source;
    machine->source_met = true;
    machine->source_heard_at = now;
}

/// Tells whether a message may speak for a machine: it comes from the machine itself or the name server's.
///
/// The first message on a transport sets the machine's address there when no
/// other is known. A known address takes the place of one that was only
/// first to arrive.
///
/// @param[in,out] e Engine holding the players.
/// @param[in,out] machine The machine's entry; one of this machine's own is never spoken for.
/// @param source Address the message arrived from.
/// @param stream True for a control message or stream data, false for datagram data.
/// @param now Current time in milliseconds.
/// @return True when it may.
bool speaks_for(
    Engine* e, EnginePlayer* machine, const Address& source, bool stream, uint32_t now
) {
    if (machine->local)
        return false;
    Address* kept = stream ? &machine->stream_source : &machine->datagram_source;
    const bool known = known_address(*machine, source) || same_ip(source, *kept);
    if (!known && from_name_server(e, source))
        return true;
    if (!known && !address_ip_is_zero(*kept))
        return false;
    if (!address_ip_is_zero(source) && !(stream && machine->source_met))
        *kept = source;
    machine->source_heard_at = now;
    return true;
}

/// Tells whether a machine may announce a player.
///
/// The name server announces machines; a machine, or the name server for
/// it, announces its own players. A player can arrive ahead of its machine's
/// announcement, which comes on another stream, so a machine other than the
/// name server takes a player whose machine it does not know yet.
///
/// @param[in,out] e Engine holding the players.
/// @param info The player announced.
/// @param source Address the message arrived from.
/// @param now Current time in milliseconds.
/// @return True when it may.
bool may_announce(Engine* e, const PlayerInfo& info, const Address& source, uint32_t now) {
    if (is_system(info))
        return from_name_server(e, source) || from_session_machine(e, source);
    EnginePlayer* player = find_player(e, info.id);
    if (player == nullptr)
        player = find_player(e, info.system_id);
    if (player == nullptr)
        return e->state != EngineState::open_host;
    return speaks_for(e, machine_of(e, player), source, true, now);
}

/// Counts the machines at an address that have no application player.
///
/// @param e Engine holding the players.
/// @param source The address.
/// @return The count.
uint32_t machines_without_players(const Engine* e, const Address& source) {
    uint32_t n = 0;
    for (const auto& machine : e->players) {
        if (!machine.used || machine.local || !is_system(machine.info) ||
            !known_address(machine, source))
            continue;
        bool plays = false;
        for (const auto& p : e->players)
            plays = plays || (p.used && !is_system(p.info) && p.info.system_id == machine.info.id);
        n += plays ? 0 : 1;
    }
    return n;
}

/// Tells whether an announced player that is not in the session yet may take a place.
///
/// The places are for all: one machine cannot fill them with players or with
/// machines nobody else knows.
///
/// @param[in,out] e Engine holding the players.
/// @param info The player announced.
/// @param source Address the message arrived from.
/// @return True when it may.
bool may_take_place(Engine* e, const PlayerInfo& info, const Address& source) {
    const bool host = e->state == EngineState::open_host;
    bool reserved = false;
    uint32_t machines = 0;
    for (const auto& p : e->players) {
        reserved = reserved || (p.reserved && p.info.id == info.id);
        machines += p.used && !p.local && is_system(p.info) ? 1 : 0;
    }
    if (is_system(info)) {
        // The name server lets machines in itself; nobody announces one to it.
        if (host)
            return reserved;
        return from_name_server(e, source) || machines < max_other_machines;
    }
    if (host && !reserved && e->desc.max_players != 0 && app_player_load(e) >= e->desc.max_players)
        return false;
    // The players of machines not known yet count as one machine's.
    const bool known = find_player(e, info.system_id) != nullptr;
    uint32_t same_machine = 0;
    uint32_t all = 0;
    for (const auto& p : e->players) {
        if (!p.used || is_system(p.info))
            continue;
        ++all;
        if (known ? p.info.system_id == info.system_id
                  : find_player(e, p.info.system_id) == nullptr)
            ++same_machine;
    }
    return same_machine < max_machine_players && all < max_application_players;
}

// ---- name-server handlers ----

/// Finds the machine that sent a control message, by its address and the port it listens on.
///
/// @param[in,out] e Engine holding the players.
/// @param m The message.
/// @param source Address the message arrived from.
/// @return The machine's system player, or null when no machine or more than one fits.
EnginePlayer* sending_machine(Engine* e, const Message& m, const Address& source) {
    const Address sender = sender_endpoint(m.reply_to, source);
    if (address_ip_is_zero(sender))
        return nullptr;
    EnginePlayer* found = nullptr;
    for (auto& p : e->players) {
        if (!p.used || p.local || !is_system(p.info) || p.stream_route.port != sender.port ||
            !known_address(p, sender))
            continue;
        if (found != nullptr)
            return nullptr;
        found = &p;
    }
    return found;
}

/// Takes a machine out of the session as if it had left, and tells the other machines so.
///
/// They are sent what the machine itself sends when it leaves: the departure
/// of its players, then its own.
///
/// @param[in,out] e Hosting engine.
/// @param[in,out] machine The machine's system player.
void host_remove_machine(Engine* e, EnginePlayer* machine) {
    const uint32_t system = machine->info.id;
    const auto tell_others = [e, system](uint32_t id) {
        const std::size_t n =
            encode_delete_player(own_stream(e), 0, id, e->scratch, sizeof e->scratch);
        (void)send_to_remote_systems(e, n, system);
    };
    for (const auto& p : e->players)
        if (p.used && !is_system(p.info) && p.info.system_id == system)
            tell_others(p.info.id);
    tell_others(system);
    remove_player(e, machine);
}

void host_enum_request(Engine* e, const Message& m, const Address& source) {
    if (!guid_is_zero(m.application) &&
        std::memcmp(m.application.bytes, e->desc.application_guid, 16) != 0)
        return;
    if ((m.flags & enum_flag::all) == 0) {
        const bool closed =
            (e->desc.flags & (session_flag::new_players_disabled | session_flag::join_disabled)) !=
            0;
        const bool full =
            e->desc.max_players != 0 && e->desc.current_players >= e->desc.max_players;
        if (closed || full)
            return;
    }
    if (e->password[0] != '\0' && std::strcmp(m.password, e->password) != 0 &&
        (m.flags & enum_flag::password_required) == 0)
        return;
    const std::size_t n = encode_enum_sessions_reply(
        own_stream(e), wire_desc(e), e->session_name, e->scratch, sizeof e->scratch
    );
    (void)send_stream(e, sender_endpoint(m.reply_to, source), n);
}

/// Finds the unused reservation that gives way when a request finds no place left.
///
/// It is the oldest one of the address holding the most, which must hold
/// more than one and more than the requester does. Several machines can share
/// an address, so while it holds no more than one machine can use, only a
/// reservation older than reservation_grace_ms gives way.
///
/// @param e Engine holding the players.
/// @param source Address the request arrived from.
/// @param application True when only application players' places have run out.
/// @param now Current time in milliseconds.
/// @return The reservation, or null when the request must be refused.
EnginePlayer*
yielding_reservation(Engine* e, const Address& source, bool application, uint32_t now) {
    const auto counted = [application](const EnginePlayer& p) {
        return p.reserved && !(application && is_system(p.info));
    };
    const auto held_by = [e, counted](const Address& from) {
        uint32_t n = 0;
        for (const auto& p : e->players)
            if (counted(p) && same_ip(p.reserved_for, from))
                ++n;
        return n;
    };
    const uint32_t own = held_by(source);
    uint32_t most = own > 1 ? own : 1;
    EnginePlayer* oldest = nullptr;
    for (auto& p : e->players) {
        if (!counted(p) || address_ip_is_zero(p.reserved_for))
            continue;
        const uint32_t held = held_by(p.reserved_for);
        if (held > most || (oldest != nullptr && held == most &&
                            now - p.reserved_at > now - oldest->reserved_at)) {
            most = held;
            oldest = &p;
        }
    }
    if (oldest != nullptr && most <= max_machine_reservations &&
        now - oldest->reserved_at <= reservation_grace_ms)
        return nullptr;
    return oldest;
}

void host_request_player_id(Engine* e, const Message& m, const Address& source, uint32_t now) {
    const bool system = (m.flags & player_flag::system_player) != 0;
    uint32_t result = result::ok;
    const bool closed =
        system &&
        (e->desc.flags & (session_flag::new_players_disabled | session_flag::join_disabled)) != 0;
    const bool players_full =
        !system && e->desc.max_players != 0 && app_player_load(e) >= e->desc.max_players;
    EnginePlayer* slot = free_slot(e);
    // Chosen before a reservation gives way, so that its id is issued again
    // only when no other is left.
    std::size_t id_slot = free_id_slot(e);
    if (!closed && (players_full || slot == nullptr || id_slot == max_players))
        if (EnginePlayer* yielding = yielding_reservation(e, source, players_full, now);
            yielding != nullptr) {
            *yielding = EnginePlayer{};
            slot = yielding;
            if (id_slot == max_players)
                id_slot = free_id_slot(e);
        }
    if (closed || slot == nullptr || id_slot == max_players)
        result = result::cant_create_player;
    else if (!system && e->desc.max_players != 0 && app_player_load(e) >= e->desc.max_players)
        result = result::cant_create_player;
    uint32_t id = 0;
    if (result == result::ok) {
        id = slot_id(e, id_slot);
        *slot = EnginePlayer{};
        slot->reserved = true;
        slot->reserved_at = now;
        slot->reserved_for = source;
        slot->info.id = id;
        slot->info.flags = m.flags & (player_flag::system_player);
    }
    const std::size_t n =
        encode_request_player_reply(own_stream(e), id, result, e->scratch, sizeof e->scratch);
    (void)send_stream(e, sender_endpoint(m.reply_to, source), n);
}

void host_add_forward_request(Engine* e, const Message& m, const Address& source) {
    EnginePlayer* slot = nullptr;
    for (auto& p : e->players)
        if (p.reserved && p.info.id == m.player.id && is_system(p.info) &&
            reserved_for_sender(p, source))
            slot = &p;
    const Address reply = sender_endpoint(m.reply_to, source);
    if (slot == nullptr || !is_system(m.player)) {
        const std::size_t n = encode_add_forward_reply(
            own_stream(e), result::invalid_player, e->scratch, sizeof e->scratch
        );
        (void)send_stream(e, reply, n);
        return;
    }
    if (e->password[0] != '\0' && std::strcmp(m.password, e->password) != 0) {
        *slot = EnginePlayer{};
        const std::size_t n = encode_add_forward_reply(
            own_stream(e), result::invalid_password, e->scratch, sizeof e->scratch
        );
        (void)send_stream(e, reply, n);
        return;
    }
    if (!address_ip_is_zero(source) && machines_without_players(e, source) >= max_other_machines) {
        *slot = EnginePlayer{};
        const std::size_t n = encode_add_forward_reply(
            own_stream(e), result::cant_create_player, e->scratch, sizeof e->scratch
        );
        (void)send_stream(e, reply, n);
        return;
    }
    EnginePlayer* p = add_remote_player(e, m.player, m.reply_to, source, true);
    if (p == nullptr)
        return;
    p->info.flags |= player_flag::in_group;
    announce_player(e, *p, p->info.id);

    PlayerInfo roster[max_roster_players];
    std::size_t count = 0;
    for (const auto& q : e->players)
        if (q.used && count < max_roster_players)
            roster[count++] = wire_player(q, true);
    const std::size_t n = encode_super_enum_players_reply(
        own_stream(e),
        wire_desc(e),
        e->session_name,
        e->password,
        roster,
        count,
        e->scratch,
        sizeof e->scratch
    );
    (void)send_stream(e, p->stream_route, n);
}

// ---- peer handlers ----

void peer_request_reply(Engine* e, const Message& m) {
    if (!e->request_pending || (e->state == EngineState::joining && !e->request_is_join))
        return;
    if (e->request_is_join) {
        if (m.result != result::ok) {
            fail_join(e, m.result);
            return;
        }
        EnginePlayer* slot = free_slot(e);
        if (slot == nullptr) {
            fail_join(e, result::cant_create_player);
            return;
        }
        e->system_id = m.player_id;
        EnginePlayer* self =
            add_local_player(e, slot, m.player_id, player_flag::system_player, PlayerInfo{});
        e->request_is_join = false;
        e->joined_roster_pending = true;
        // The request ends with the session's first reserved dword, which
        // the enumeration reply gave.
        const std::size_t n = encode_player_message(
            own_stream(e),
            command::add_forward_request,
            0,
            wire_player(*self, false),
            e->password,
            e->desc.reserved[0],
            e->scratch,
            sizeof e->scratch
        );
        (void)send_stream(e, e->name_server, n);
        return;
    }
    if (m.result != result::ok) {
        finish_request(e, m.result, 0);
        return;
    }
    EnginePlayer* slot = free_slot(e);
    if (slot == nullptr) {
        finish_request(e, result::cant_create_player, 0);
        return;
    }
    EnginePlayer* p = add_local_player(e, slot, m.player_id, 0, e->request_player);
    ++e->desc.current_players;
    announce_player(e, *p, 0);
    finish_request(e, result::ok, p->info.id);
}

void peer_roster(Engine* e, const Message& m, const Address& source) {
    if (!e->joined_roster_pending)
        return;
    e->joined_roster_pending = false;
    e->desc = m.desc;
    copy_name(e->session_name, m.session_name, e->config.session_name_limit);
    copy_name(e->password, m.password);
    e->desc.current_players = 0;
    for (uint32_t i = 0; i < m.roster_count; ++i) {
        const PlayerInfo& in = m.roster[i];
        if (in.id == e->system_id)
            continue;
        EnginePlayer* p = add_remote_player(e, in, m.reply_to, source, false);
        if (p != nullptr && (in.flags & player_flag::name_server) != 0) {
            e->name_server_id = in.id;
            if (in.has_addresses)
                e->name_server = p->stream_route;
        }
    }
    e->state = EngineState::open_client;
    finish_request(e, result::ok, e->system_id);
}

void handle_control(Engine* e, const Message& m, const Address& source, uint32_t now) {
    const bool host = e->state == EngineState::open_host;
    if (is_open(e))
        heard_from_endpoint(e, sender_endpoint(m.reply_to, source));
    switch (m.command) {
    case command::enum_sessions:
        if (host)
            host_enum_request(e, m, source);
        return;
    case command::enum_sessions_reply: {
        if (!guid_is_zero(e->enum_application) &&
            std::memcmp(m.desc.application_guid, e->enum_application.bytes, 16) != 0)
            return;
        SessionEntry answer{};
        std::memcpy(answer.instance.bytes, m.desc.instance_guid, sizeof answer.instance.bytes);
        answer.desc = m.desc;
        copy_name(answer.name, m.session_name, e->config.session_name_limit);
        answer.host = sender_endpoint(m.reply_to, source);
        const auto sessions = e->session_table();
        std::size_t slot = 0;
        while (slot < e->session_count && !guid_equal(sessions[slot].instance, answer.instance))
            ++slot;
        if (slot == sessions.size() ||
            (e->accept_session && !e->accept_session(e->browser_context, slot, answer)))
            return;
        sessions[slot] = answer;
        if (slot == e->session_count)
            ++e->session_count;
        return;
    }
    case command::request_player_id:
        if (host)
            host_request_player_id(e, m, source, now);
        return;
    case command::request_player_reply:
        if (from_name_server(e, source))
            peer_request_reply(e, m);
        return;
    case command::add_forward_request:
        if (host) {
            const bool known = find_player(e, m.player.id) != nullptr;
            host_add_forward_request(e, m, source);
            if (!known)
                meet_machine(find_player(e, m.player.id), source, now);
        }
        return;
    case command::add_forward_reply:
        if (e->state == EngineState::joining && from_name_server(e, source))
            fail_join(e, m.result != result::ok ? m.result : result::generic);
        return;
    case command::super_enum_players_reply:
        if (e->state == EngineState::joining && from_name_server(e, source)) {
            peer_roster(e, m, source);
            if (e->state == EngineState::open_client)
                meet_machine(find_player(e, e->name_server_id), source, now);
        }
        return;
    case command::create_player:
    case command::add_forward:
        if ((is_open(e) || e->state == EngineState::joining) &&
            may_announce(e, m.player, source, now)) {
            const bool known = find_player(e, m.player.id) != nullptr;
            if (!known && !may_take_place(e, m.player, source))
                return;
            EnginePlayer* p = add_remote_player(e, m.player, m.reply_to, source, true);
            if (p != nullptr && p->reserved)
                p->reserved = false;
            if (m.command == command::add_forward) {
                const std::size_t n = encode_add_forward_ack(
                    own_stream(e), m.player.id, e->scratch, sizeof e->scratch
                );
                (void)send_stream(e, sender_endpoint(m.reply_to, source), n);
            }
            // A machine just met, not one already listed. This machine's
            // players go straight to it. An application player's
            // announcement does not answer, so the two do not bounce it.
            if (!known && p != nullptr && is_system(p->info))
                send_local_application_players(e, p->stream_route);
        }
        return;
    case command::delete_player:
        if (EnginePlayer* p = find_player(e, m.player_id);
            p != nullptr && speaks_for(e, machine_of(e, p), source, true, now))
            remove_player(e, p);
        return;
    case command::session_desc_changed:
        if (e->state == EngineState::open_client && from_name_server(e, source)) {
            e->desc = m.desc;
            copy_name(e->session_name, m.session_name, e->config.session_name_limit);
            copy_name(e->password, m.password);
            post_session_desc(e);
        }
        return;
    case command::ping: {
        if (!is_open(e))
            return;
        // The reply echoes the ping's player id and tick. A pinging player
        // the session does not hold is told by the name server that it is
        // not in the session, and ignored by any other machine.
        const EnginePlayer* sys = nullptr;
        if (!player_route(e, m.player_id, &sys) || sys->local) {
            if (host)
                send_you_are_dead(e, m, source);
            return;
        }
        const std::size_t n = encode_ping(
            own_stream(e), command::ping_reply, m.player_id, m.tick, e->scratch, sizeof e->scratch
        );
        (void)send_stream(e, sys->stream_route, n);
        return;
    }
    case command::ping_reply:
        // The machine was heard from above; a reply naming a player the
        // session does not hold is answered as a ping would be.
        if (host && find_player(e, m.player_id) == nullptr)
            send_you_are_dead(e, m, source);
        return;
    case command::i_am_name_server: {
        if (!is_open(e))
            return;
        if (host) {
            send_you_are_dead(e, m, source);
            return;
        }
        EnginePlayer* server = find_player(e, m.player_id);
        if (server == nullptr || server->local || !is_system(server->info) ||
            !speaks_for(e, server, source, true, now))
            return;
        for (auto& p : e->players)
            if (p.used && is_system(p.info))
                p.info.flags &= ~player_flag::name_server;
        server->info.flags |= player_flag::name_server;
        if (m.player.has_addresses && m.player.stream.port != 0)
            set_endpoints(*server, m.player, m.reply_to, source);
        e->name_server_id = server->info.id;
        e->name_server = server->stream_route;
        e->awaiting_name_server = false;
        return;
    }
    case command::you_are_dead:
        // Only the name server says who is in the session. A machine that sends
        // this to the name server takes itself out, and nobody else.
        if (host) {
            if (EnginePlayer* machine = sending_machine(e, m, source); machine != nullptr)
                host_remove_machine(e, machine);
        } else if (is_open(e) && !e->session_lost && from_name_server(e, source)) {
            lose_session(e);
        }
        return;
    case command::player_data_changed:
        if (EnginePlayer* p = find_player(e, m.player_id);
            is_open(e) && p != nullptr && speaks_for(e, machine_of(e, p), source, true, now)) {
            p->info.data_size = m.player.data_size;
            std::memcpy(p->info.data, m.player.data, m.player.data_size);
            if (!is_system(p->info))
                post_player_data(e, p->info);
        }
        return;
    case command::player_name_changed:
        if (EnginePlayer* p = find_player(e, m.player_id);
            is_open(e) && p != nullptr && speaks_for(e, machine_of(e, p), source, true, now)) {
            p->info.has_short_name = m.player.has_short_name;
            p->info.has_long_name = m.player.has_long_name;
            copy_name(p->info.short_name, m.player.short_name);
            copy_name(p->info.long_name, m.player.long_name);
            if (!is_system(p->info))
                post_player_name(e, p->info);
        }
        return;
    default:
        return;
    }
}

void deliver_data(
    Engine* e,
    uint32_t from,
    uint32_t to,
    const uint8_t* payload,
    std::size_t size,
    const Address& source,
    bool stream,
    uint32_t now
) {
    if (!is_open(e))
        return;
    EnginePlayer* sender = find_player(e, from);
    if (sender == nullptr || sender->local)
        return;
    EnginePlayer* machine = machine_of(e, sender);
    // A machine whose address changed during the game goes on playing once
    // nothing has come from its old one for a while.
    if (!speaks_for(e, machine, source, stream, now) &&
        (machine->local || now - machine->source_heard_at < address_silence_ms))
        return;
    heard_from_player(e, from);
    if (to == all_players_id) {
        deliver_local(e, from, from, payload, size, false);
        return;
    }
    const EnginePlayer* target = find_player(e, to);
    if (target != nullptr && target->local)
        (void)queue_push(e, from, to, payload, size);
}

bool known_remote(Engine* e, uint32_t id) {
    const EnginePlayer* p = find_player(e, id);
    return p != nullptr && !p->local;
}

} // namespace

namespace {

/// Reads a string an image points to.
///
/// @param image Message image.
/// @param size Image length in bytes.
/// @param field Offset of the field holding the string's offset.
/// @param[out] s The string, pointing into image; left as it is for an offset of 0.
/// @return False when the string starts outside the image or has no terminator within it.
bool image_string_at(const uint8_t* image, std::size_t size, std::size_t field, const char** s) {
    const uint32_t at = load_u32(image + field);
    if (at == 0)
        return true;
    if (at >= size || std::memchr(image + at, 0, size - at) == nullptr)
        return false;
    *s = reinterpret_cast<const char*>(image + at);
    return true;
}

/// Reads the data block an image points to.
///
/// @param image Message image.
/// @param size Image length in bytes.
/// @param data_field Offset of the field holding the data's offset.
/// @param size_field Offset of the field holding the data's size.
/// @param[out] data The data, pointing into image; null for none.
/// @param[out] data_size The data's size in bytes.
/// @return False when the data lies outside the image, or has a size but no offset.
bool image_data_at(
    const uint8_t* image,
    std::size_t size,
    std::size_t data_field,
    std::size_t size_field,
    const uint8_t** data,
    uint32_t* data_size
) {
    const uint32_t at = load_u32(image + data_field);
    *data_size = load_u32(image + size_field);
    if (at == 0)
        return *data_size == 0;
    if (at > size || size - at < *data_size)
        return false;
    *data = image + at;
    return true;
}

} // namespace

bool read_system_message_type(const uint8_t* image, std::size_t size, uint32_t* type) noexcept {
    if (image == nullptr || type == nullptr || size < sizeof(uint32_t))
        return false;
    *type = load_u32(image);
    return true;
}

bool decode_player_destroyed_image(
    const uint8_t* image, std::size_t size, PlayerDestroyedView* out
) noexcept {
    if (image == nullptr || out == nullptr || size < system_message::destroy_id_end ||
        load_u32(image) != static_cast<uint32_t>(SystemMessageType::player_destroyed))
        return false;
    out->player_type = load_u32(image + 4);
    out->id = load_u32(image + system_message::destroy_id);
    return true;
}

bool decode_create_player_image(
    const uint8_t* image, std::size_t size, CreatePlayerView* out
) noexcept {
    if (image == nullptr || out == nullptr || size < system_message::create_bytes ||
        load_u32(image) != static_cast<uint32_t>(SystemMessageType::player_created))
        return false;
    CreatePlayerView v{};
    v.id = load_u32(image + system_message::create_id);
    v.current_players = load_u32(image + system_message::create_current_players);
    if (!image_data_at(
            image,
            size,
            system_message::create_data,
            system_message::create_data_size,
            &v.data,
            &v.data_size
        ))
        return false;
    if (!image_string_at(
            image, size, system_message::create_name + system_message::name_short, &v.short_name
        ) ||
        !image_string_at(
            image, size, system_message::create_name + system_message::name_long, &v.long_name
        ))
        return false;
    *out = v;
    return true;
}

bool decode_player_data_image(
    const uint8_t* image, std::size_t size, PlayerDataView* out
) noexcept {
    if (image == nullptr || out == nullptr || size < system_message::player_data_bytes ||
        load_u32(image) != static_cast<uint32_t>(SystemMessageType::player_data_changed) ||
        load_u32(image + 4) != system_message::player_type_player)
        return false;
    PlayerDataView v{};
    v.id = load_u32(image + system_message::player_data_id);
    if (!image_data_at(
            image,
            size,
            system_message::player_data_data,
            system_message::player_data_size,
            &v.data,
            &v.data_size
        ))
        return false;
    *out = v;
    return true;
}

bool decode_player_name_image(
    const uint8_t* image, std::size_t size, PlayerNameView* out
) noexcept {
    if (image == nullptr || out == nullptr || size < system_message::player_name_bytes ||
        load_u32(image) != static_cast<uint32_t>(SystemMessageType::player_name_changed) ||
        load_u32(image + 4) != system_message::player_type_player)
        return false;
    PlayerNameView v{};
    v.id = load_u32(image + system_message::player_name_id);
    if (!image_string_at(
            image,
            size,
            system_message::player_name_name + system_message::name_short,
            &v.short_name
        ) ||
        !image_string_at(
            image, size, system_message::player_name_name + system_message::name_long, &v.long_name
        ))
        return false;
    *out = v;
    return true;
}

void engine_init(Engine* e, const EngineConfig& config, const EngineIo& io) noexcept {
    // Engine is trivially copyable and too large for a temporary.
    std::memset(static_cast<void*>(e), 0, sizeof *e);
    e->state = EngineState::idle;
    e->config = config;
    e->io = io;
    e->rng = config.seed;
}

uint32_t engine_host(
    Engine* e, const SessionDesc& desc, const char* name, const char* password, uint32_t now
) noexcept {
    (void)now;
    if (e->state != EngineState::idle)
        return result::already_initialized;
    for (auto& p : e->players)
        p = EnginePlayer{};
    e->desc = desc;
    e->desc.size = static_cast<uint32_t>(session_desc_bytes);
    for (std::size_t i = 0; i < 16; i += 4)
        store_u32(e->desc.instance_guid + i, next_random(e));
    // Ids that begin as a control message does are misheard by older copies of the
    // game and by the original.
    do
        e->id_key = next_random(e);
    while ((e->id_key >> 20) == dplay_envelope_token);
    e->desc.reserved[0] = e->id_key;
    e->desc.current_players = 0;
    copy_name(e->session_name, name, e->config.session_name_limit);
    copy_name(e->password, password);
    if (e->password[0] != '\0')
        e->desc.flags |= session_flag::password_required;
    for (auto& u : e->uniqueness)
        u = 1;
    e->system_id = slot_id(e, 0);
    e->name_server_id = e->system_id;
    add_local_player(
        e,
        &e->players[0],
        e->system_id,
        player_flag::system_player | player_flag::name_server,
        PlayerInfo{}
    );
    e->session_lost = false;
    e->awaiting_name_server = false;
    e->ping_timer_running = false;
    e->state = EngineState::open_host;
    return result::ok;
}

uint32_t engine_enum_sessions(
    Engine* e, const Guid& application, const uint8_t target_ip[4], uint32_t now
) noexcept {
    (void)now;
    e->enum_application = application;
    e->session_count = 0;
    Address to{};
    std::memcpy(to.ip, target_ip, 4);
    to.port = e->config.enum_port;
    const std::size_t n = encode_enum_sessions(
        own_stream(e),
        application,
        nullptr,
        enum_flag::available | enum_flag::return_status,
        e->scratch,
        sizeof e->scratch
    );
    if (n == 0 || e->io.send_datagram == nullptr)
        return result::no_connection;
    stamp_sender_address(e, to, n);
    if (!e->io.send_datagram(e->io.context, to, e->scratch, n))
        return result::no_connection;
    return result::ok;
}

uint32_t engine_join(Engine* e, const Guid& instance, const char* password, uint32_t now) noexcept {
    if (e->state != EngineState::idle)
        return result::already_initialized;
    const auto sessions = e->session_table();
    const SessionEntry* entry = nullptr;
    for (uint32_t i = 0; i < e->session_count; ++i)
        if (guid_equal(sessions[i].instance, instance))
            entry = &sessions[i];
    if (entry == nullptr)
        return result::no_sessions;
    for (auto& p : e->players)
        p = EnginePlayer{};
    e->desc = entry->desc;
    copy_name(e->session_name, entry->name, e->config.session_name_limit);
    copy_name(e->password, password);
    e->name_server = entry->host;
    e->session_lost = false;
    e->awaiting_name_server = false;
    e->ping_timer_running = false;
    e->state = EngineState::joining;
    e->request_pending = true;
    e->request_is_join = true;
    e->request_started = now;
    e->request_result = result::connecting;
    const std::size_t n = encode_request_player_id(
        own_stream(e), request_flags_system, e->scratch, sizeof e->scratch
    );
    if (!send_stream(e, e->name_server, n)) {
        fail_join(e, result::no_connection);
        return result::no_connection;
    }
    return result::ok;
}

uint32_t engine_join_status(const Engine* e) noexcept {
    if (e->state == EngineState::open_client)
        return result::ok;
    if (e->state == EngineState::joining)
        return result::connecting;
    return e->request_result != result::ok ? e->request_result : result::generic;
}

uint32_t engine_create_player(
    Engine* e,
    const char* short_name,
    const char* long_name,
    const uint8_t* data,
    std::size_t data_size,
    uint32_t now,
    uint32_t* id
) noexcept {
    if (!is_open(e))
        return result::no_connection;
    if (data_size > max_player_data_bytes || (data == nullptr && data_size != 0))
        return result::invalid_params;
    if (e->request_pending)
        return result::connecting;
    PlayerInfo shape{};
    shape.has_short_name = short_name != nullptr;
    shape.has_long_name = long_name != nullptr;
    copy_name(shape.short_name, short_name);
    copy_name(shape.long_name, long_name);
    shape.data_size = static_cast<uint16_t>(data_size);
    if (data_size != 0)
        std::memcpy(shape.data, data, data_size);

    if (e->state == EngineState::open_host) {
        EnginePlayer* slot = free_slot(e);
        const std::size_t id_slot = free_id_slot(e);
        if (slot == nullptr || id_slot == max_players ||
            (e->desc.max_players != 0 && app_player_load(e) >= e->desc.max_players))
            return result::cant_create_player;
        const uint32_t new_id = slot_id(e, id_slot);
        EnginePlayer* p = add_local_player(e, slot, new_id, 0, shape);
        ++e->desc.current_players;
        announce_player(e, *p, 0);
        finish_request(e, result::ok, new_id);
        if (id != nullptr)
            *id = new_id;
        return result::ok;
    }
    e->request_player = shape;
    e->request_pending = true;
    e->request_is_join = false;
    e->request_started = now;
    e->request_result = result::connecting;
    const std::size_t n = encode_request_player_id(
        own_stream(e), request_flags_player, e->scratch, sizeof e->scratch
    );
    if (!send_stream(e, e->name_server, n)) {
        finish_request(e, result::no_connection, 0);
        return result::no_connection;
    }
    return result::connecting;
}

uint32_t engine_create_player_status(const Engine* e, uint32_t* id) noexcept {
    if (e->request_pending)
        return result::connecting;
    if (id != nullptr)
        *id = e->request_id;
    return e->request_result;
}

uint32_t engine_destroy_player(Engine* e, uint32_t id) noexcept {
    EnginePlayer* p = find_player(e, id);
    if (!is_open(e) || p == nullptr || !p->local || is_system(p->info))
        return result::invalid_player;
    const std::size_t n = encode_delete_player(own_stream(e), 0, id, e->scratch, sizeof e->scratch);
    (void)send_to_remote_systems(e, n, 0);
    *p = EnginePlayer{};
    if (e->desc.current_players != 0)
        --e->desc.current_players;
    return result::ok;
}

uint32_t engine_set_player_name(
    Engine* e, uint32_t id, const char* short_name, const char* long_name
) noexcept {
    if (!is_open(e))
        return result::no_connection;
    EnginePlayer* p = find_player(e, id);
    if (p == nullptr || !p->local || is_system(p->info))
        return result::invalid_player;
    p->info.has_short_name = short_name != nullptr;
    p->info.has_long_name = long_name != nullptr;
    copy_name(p->info.short_name, short_name);
    copy_name(p->info.long_name, long_name);
    const std::size_t n = encode_player_name_changed(
        own_stream(e),
        0,
        id,
        p->info.has_short_name ? p->info.short_name : nullptr,
        p->info.has_long_name ? p->info.long_name : nullptr,
        e->scratch,
        sizeof e->scratch
    );
    if (n == 0)
        return result::generic;
    (void)send_to_remote_systems(e, n, 0);
    return result::ok;
}

uint32_t
engine_set_player_data(Engine* e, uint32_t id, const uint8_t* data, std::size_t size) noexcept {
    if (!is_open(e))
        return result::no_connection;
    if (size > max_player_data_bytes || (data == nullptr && size != 0))
        return result::invalid_params;
    EnginePlayer* p = find_player(e, id);
    if (p == nullptr || !p->local || is_system(p->info))
        return result::invalid_player;
    p->info.data_size = static_cast<uint16_t>(size);
    if (size != 0)
        std::memcpy(p->info.data, data, size);
    if ((e->desc.flags & session_flag::no_data_messages) != 0)
        return result::ok;
    const std::size_t n = encode_player_data_changed(
        own_stream(e), 0, id, p->info.data, size, e->scratch, sizeof e->scratch
    );
    if (n == 0)
        return result::generic;
    (void)send_to_remote_systems(e, n, 0);
    return result::ok;
}

uint32_t engine_set_session_desc(
    Engine* e, const SessionDesc& desc, const char* name, const char* password
) noexcept {
    if (e->state != EngineState::open_host)
        return result::access_denied;
    SessionDesc d = desc;
    d.size = static_cast<uint32_t>(session_desc_bytes);
    std::memcpy(d.instance_guid, e->desc.instance_guid, 16);
    std::memcpy(d.application_guid, e->desc.application_guid, 16);
    d.reserved[0] = e->id_key;
    d.current_players = e->desc.current_players;
    e->desc = d;
    copy_name(e->session_name, name, e->config.session_name_limit);
    copy_name(e->password, password);
    if (e->password[0] != '\0')
        e->desc.flags |= session_flag::password_required;
    // The description's string fields are never 0 in this message: they
    // hold the strings' offsets, which receivers read the strings by.
    SessionDesc wire = wire_desc(e);
    wire.name_pointer = session_desc_changed_name_offset;
    wire.password_pointer =
        e->publish_without_password ? 0 : session_desc_changed_password_offset(e->session_name);
    const std::size_t n = encode_session_desc_changed(
        own_stream(e), 0, wire, e->session_name, e->password, e->scratch, sizeof e->scratch
    );
    if (n == 0)
        return result::generic;
    (void)send_to_remote_systems(e, n, 0);
    return result::ok;
}

uint32_t engine_send(
    Engine* e,
    uint32_t from_id,
    uint32_t to_id,
    uint32_t flags,
    const uint8_t* data,
    std::size_t size
) noexcept {
    if (!is_open(e))
        return result::no_connection;
    const EnginePlayer* from = find_player(e, from_id);
    if (from == nullptr || !from->local)
        return result::invalid_player;
    if (data == nullptr && size != 0)
        return result::invalid_params;
    const bool guaranteed = (flags & send_guaranteed) != 0;
    if (!guaranteed && size + data_ids_bytes > max_datagram_bytes)
        return result::send_too_big;
    const std::size_t n =
        guaranteed
            ? encode_stream_data(
                  own_stream(e), from_id, to_id, data, size, e->scratch, sizeof e->scratch
              )
            : encode_datagram_data(from_id, to_id, data, size, e->scratch, sizeof e->scratch);
    if (n == 0)
        return result::send_too_big;

    const auto send_to = [&](const EnginePlayer& system) {
        if (guaranteed)
            return send_stream(e, system.stream_route, n);
        return e->io.send_datagram != nullptr &&
               e->io.send_datagram(e->io.context, system.datagram_route, e->scratch, n);
    };
    if (to_id == all_players_id) {
        bool ok = true;
        for (const auto& p : e->players)
            if (p.used && !p.local && is_system(p.info))
                ok = send_to(p) && ok;
        deliver_local(e, from_id, from_id, data, size, false);
        return ok ? result::ok : result::generic;
    }
    const EnginePlayer* target = find_player(e, to_id);
    if (target == nullptr)
        return result::invalid_player;
    if (target->local)
        return queue_push(e, from_id, to_id, data, size) ? result::ok : result::out_of_memory;
    const EnginePlayer* system = nullptr;
    if (!player_route(e, to_id, &system))
        return result::invalid_player;
    return send_to(*system) ? result::ok : result::generic;
}

uint32_t engine_receive(
    Engine* e, uint32_t* from_id, uint32_t* to_id, uint8_t* buffer, uint32_t* size
) noexcept {
    if (size == nullptr)
        return result::invalid_params;
    if (e->queue_count == 0)
        return result::no_messages;
    const QueuedMessage& q = e->queue[e->queue_head];
    if (*size < q.size || (buffer == nullptr && q.size != 0)) {
        *size = q.size;
        return result::buffer_too_small;
    }
    if (q.size != 0)
        std::memcpy(buffer, e->queue_bytes + q.offset, q.size);
    *size = q.size;
    if (from_id != nullptr)
        *from_id = q.from_id;
    if (to_id != nullptr)
        *to_id = q.to_id;
    e->bytes_start = q.offset + q.size;
    e->queue_head = (e->queue_head + 1) % receive_queue_entries;
    if (--e->queue_count == 0)
        e->bytes_start = e->bytes_end = 0;
    return result::ok;
}

void engine_close(Engine* e) noexcept {
    if (is_open(e)) {
        for (int pass = 0; pass < 2; ++pass)
            for (const auto& p : e->players) {
                if (!p.used || !p.local || is_system(p.info) != (pass == 1))
                    continue;
                const std::size_t n = encode_delete_player(
                    own_stream(e), 0, p.info.id, e->scratch, sizeof e->scratch
                );
                (void)send_to_remote_systems(e, n, 0);
            }
    }
    const EngineConfig config = e->config;
    const EngineIo io = e->io;
    const uint32_t rng = e->rng;
    for (auto& p : e->players)
        p = EnginePlayer{};
    e->state = EngineState::idle;
    e->request_pending = false;
    e->joined_roster_pending = false;
    e->queue_head = e->queue_count = e->bytes_start = e->bytes_end = 0;
    e->session_count = 0;
    e->system_id = e->name_server_id = 0;
    e->awaiting_name_server = false;
    e->ping_timer_running = false;
    e->config = config;
    e->io = io;
    e->rng = rng;
}

void engine_on_stream(
    Engine* e, const Address& source, const uint8_t* bytes, std::size_t size, uint32_t now
) noexcept {
    const ParseError r = decode_message(bytes, size, &e->message);
    if (r == ParseError::ok) {
        learn_local_route(e, e->message.reply_to, source);
        handle_control(e, e->message, source, now);
        return;
    }
    if (r == ParseError::not_control) {
        DataMessage d{};
        if (decode_stream_data(bytes, size, &d) == ParseError::ok)
            deliver_data(e, d.from_id, d.to_id, d.payload, d.payload_size, source, true, now);
    }
}

void engine_on_datagram(
    Engine* e, const Address& source, const uint8_t* bytes, std::size_t size, uint32_t now
) noexcept {
    if (bytes == nullptr || size < data_ids_bytes)
        return;
    // The ids of a session can begin with the same bits as a control message, by chance of its
    // key. Only a datagram that reads as one is a control message.
    if (decode_message(bytes, size, &e->message) == ParseError::ok) {
        // A datagram can name another machine's address as its own, so it
        // takes no machine out of the name server's session this way.
        if (e->state != EngineState::open_host || e->message.command != command::you_are_dead)
            handle_control(e, e->message, source, now);
        return;
    }
    std::size_t at = 0;
    if (!known_remote(e, load_u32(bytes))) {
        if (size < data_ids_bytes + 2 || !known_remote(e, load_u32(bytes + 2)))
            return;
        at = 2;
    }
    deliver_data(
        e,
        load_u32(bytes + at),
        load_u32(bytes + at + 4),
        bytes + at + data_ids_bytes,
        size - at - data_ids_bytes,
        source,
        false,
        now
    );
}

void engine_poll(Engine* e, uint32_t now) noexcept {
    if ((e->request_pending || e->joined_roster_pending) &&
        now - e->request_started > e->config.request_timeout_ms) {
        if (e->state == EngineState::joining)
            fail_join(e, result::timeout);
        else
            finish_request(e, result::timeout, 0);
    }
    if (e->state == EngineState::open_host)
        for (auto& p : e->players)
            if (p.reserved && !p.used && now - p.reserved_at > reservation_timeout_ms)
                p = EnginePlayer{};
    run_ping_timer(e, now);
}

const EnginePlayer* engine_find_player(const Engine* e, uint32_t id) noexcept {
    return find_player(const_cast<Engine*>(e), id);
}

uint32_t engine_machines_at(const Engine* e, const Address& address) noexcept {
    uint32_t n = 0;
    bool joining = e->state == EngineState::joining && same_ip(e->name_server, address);
    for (const auto& p : e->players) {
        if (!is_system(p.info))
            continue;
        if (p.used && !p.local && known_address(p, address))
            ++n;
        joining = joining || (p.reserved && same_ip(p.reserved_for, address));
    }
    return n + (joining ? 1 : 0);
}

bool engine_can_take_stream(const Engine* e, std::size_t size) noexcept {
    if (e->queue_count == 0)
        return true;
    std::size_t copies = 0;
    for (const auto& p : e->players)
        copies += p.used && p.local && !is_system(p.info) ? 1 : 0;
    if (copies == 0)
        copies = 1;
    return e->queue_count + copies + receive_reserve_entries <= receive_queue_entries &&
           e->bytes_end - e->bytes_start + size * copies + receive_reserve_bytes <=
               receive_queue_bytes;
}

bool engine_can_take_datagram(const Engine* e) noexcept {
    return e->queue_count <= receive_queue_entries / 2 &&
           e->bytes_end - e->bytes_start <= receive_queue_bytes / 2;
}

uint32_t engine_player_count(const Engine* e) noexcept {
    uint32_t n = 0;
    for (const auto& p : e->players)
        if (p.used && !is_system(p.info))
            ++n;
    return n;
}

} // namespace oa::netgame::dplay
