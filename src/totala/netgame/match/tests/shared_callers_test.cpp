// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The ten-seat callers of the shared lookups: record bodies keep the bytes
// the wire writes, a seat id still finds its slot, the host id is the seat
// whose setup block carries the host bit, and the pump admits a narrow
// record from its type byte only while that type is allowed in this phase.

#include "oa/netgame/match/net_match.hpp"
#include "oa/netgame/match/packet_layer.hpp"
#include "oa/netgame/player_slots.hpp"
#include "oa/netgame/records.hpp"
#include "oa/test/check.hpp"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <deque>
#include <initializer_list>
#include <memory>
#include <vector>

namespace {

struct Datagram {
    uint32_t from{};
    uint32_t to{};
    std::vector<uint8_t> bytes;
};

struct Wire {
    std::deque<Datagram> queue;
};

uint32_t
wire_send(void* context, uint32_t from, uint32_t to, uint32_t, const uint8_t* data, uint32_t size) {
    static_cast<Wire*>(context)->queue.push_back(
        {from, to, std::vector<uint8_t>(data, data + size)}
    );
    return oa::netgame::transport_result::ok;
}

uint32_t wire_drop(void*, uint32_t, uint32_t, uint32_t, const uint8_t*, uint32_t) {
    return oa::netgame::transport_result::ok;
}

uint32_t
wire_receive(void* context, uint32_t* from, uint32_t* to, uint8_t* buffer, uint32_t* size) {
    auto* wire = static_cast<Wire*>(context);
    if (wire->queue.empty())
        return oa::netgame::transport_result::no_messages;
    const auto& datagram = wire->queue.front();
    if (datagram.bytes.size() > *size) {
        *size = static_cast<uint32_t>(datagram.bytes.size());
        return oa::netgame::transport_result::buffer_too_small;
    }
    std::memcpy(buffer, datagram.bytes.data(), datagram.bytes.size());
    *size = static_cast<uint32_t>(datagram.bytes.size());
    *from = datagram.from;
    *to = datagram.to;
    wire->queue.pop_front();
    return oa::netgame::transport_result::ok;
}

struct Seen {
    int count{};
    uint8_t first{};
};

void on_seen(void* context, uint32_t, const uint8_t* record, std::size_t size) {
    auto* seen = static_cast<Seen*>(context);
    if (seen->count == 0 && size != 0)
        seen->first = record[0];
    ++seen->count;
}

oa::World* two_seats(
    uint32_t first_id,
    uint8_t first_status,
    uint32_t second_id,
    uint8_t second_status,
    uint32_t local_index
) {
    oa::World* world = oa::world_create();
    const oa::WorldCapacity capacity{4, 2, 0};
    OA_CHECK(world != nullptr && oa::world_alloc_tables(world, &capacity) != 0);
    auto& first = world->game.players[0];
    first.index = 0;
    first.in_use = 1;
    first.player_id = first_id;
    first.status = first_status;
    auto& second = world->game.players[1];
    second.index = 1;
    second.in_use = 1;
    second.player_id = second_id;
    second.status = second_status;
    world->game.local_player_index = static_cast<uint8_t>(local_index);
    world->game.session_flags = oa::ui::frontend_multiplayer::kNetFlagLive;
    return world;
}

void seat_wrappers_keep_the_slot() {
    auto game = std::make_unique<oa::Game>();
    auto& players = game->players;
    players[0].status = OA_PLAYER_STATUS_LOCAL;
    players[0].in_use = 1;
    players[0].player_id = 7;
    players[1].status = OA_PLAYER_STATUS_MIRRORED;
    players[1].player_id = 9;
    const auto slot = oa::netgame::player_slot_of(*game, 9);
    const auto missing = oa::netgame::player_slot_of(*game, 11);
    OA_CHECK(slot == 1);
    OA_CHECK(missing == oa::netgame::no_player_slot);
    OA_CHECK(oa::netgame::first_local_player_id(*game) == 7);
}

void host_id_follows_the_setup_bit() {
    oa::World* world = oa::world_create();
    OA_CHECK(world != nullptr);
    auto& host = world->game.players[0];
    host.in_use = 1;
    host.player_id = 0x42;
    host.info = 1;
    world->player_info[0].role = 0x01;
    oa::netgame::match::NetMatch match{};
    match.world = world;
    const auto id = oa::netgame::match::net_match_host_id(&match);
    OA_CHECK(id == 0x42u);
    world->player_info[0].role = 0;
    const auto none = oa::netgame::match::net_match_host_id(&match);
    OA_CHECK(none == oa::netgame::no_player_id);
    const auto route = oa::netgame::match::net_match_local_route(&match);
    OA_CHECK(route == oa::netgame::no_player_id);
    host.status = OA_PLAYER_STATUS_LOCAL;
    const auto local = oa::netgame::match::net_match_local_route(&match);
    OA_CHECK(local == 0x42u);
    oa::world_destroy(world);
}

void designate_host_ors_the_role() {
    oa::World* world = oa::world_create();
    OA_CHECK(world != nullptr);
    auto& players = world->game.players;
    for (uint32_t slot = 0; slot < OA_PLAYER_COUNT; ++slot)
        players[slot].info = slot + 1;
    const auto seat = [&](uint8_t slot, uint8_t status, uint32_t id) {
        players[slot].in_use = 1;
        players[slot].status = status;
        players[slot].player_id = id;
    };
    seat(0, OA_PLAYER_STATUS_LOCAL, 0x10);
    seat(1, OA_PLAYER_STATUS_MIRRORED, 0x80000001u);
    seat(2, OA_PLAYER_STATUS_COMPUTER, 0xfffffff0u);
    world->player_info[1].role = 0x20;
    oa::netgame::match::net_match_designate_host(world);
    OA_CHECK(world->player_info[1].role == 0x21);
    OA_CHECK(world->player_info[0].role == 0);
    OA_CHECK(world->player_info[2].role == 0);

    for (uint32_t slot = 0; slot < OA_PLAYER_COUNT; ++slot) {
        players[slot].in_use = 0;
        players[slot].status = OA_PLAYER_STATUS_FREE;
        players[slot].player_id = 0xffffffffu;
        world->player_info[slot].role = 0;
    }
    seat(0, OA_PLAYER_STATUS_COMPUTER, 0x50);
    seat(1, OA_PLAYER_STATUS_LOCAL, 0x50);
    seat(2, OA_PLAYER_STATUS_MIRRORED, 0x10);
    oa::netgame::match::net_match_designate_host(world);
    OA_CHECK(world->player_info[0].role == 0x01);
    OA_CHECK(world->player_info[1].role == 0);
    OA_CHECK(world->player_info[2].role == 0);

    for (uint32_t slot = 0; slot < OA_PLAYER_COUNT; ++slot) {
        players[slot].in_use = 0;
        players[slot].status = OA_PLAYER_STATUS_FREE;
        players[slot].player_id = 0xffffffffu;
        world->player_info[slot].role = 0;
    }
    seat(4, OA_PLAYER_STATUS_COMPUTER, 0x40);
    seat(6, OA_PLAYER_STATUS_COMPUTER, 0);
    // The record after the ten seats is not a seat. Its id must not be chosen.
    world->game.no_player.player_id = 0xeeeeeeeeu;
    oa::netgame::match::net_match_designate_host(world);
    OA_CHECK(world->player_info[6].role == 0x01);
    OA_CHECK(world->player_info[4].role == 0);
    oa::world_destroy(world);
}

template <class Record>
void body_keeps(const Record& record, std::size_t length, std::initializer_list<uint8_t> expect) {
    uint8_t bytes[32]{};
    std::size_t written = 0;
    const auto error = oa::netgame::encode_record(record, bytes, sizeof bytes, &written);
    OA_CHECK(error == oa::netgame::WireError::ok);
    OA_CHECK(written == length);
    std::size_t index = 0;
    for (const uint8_t byte : expect) {
        OA_CHECK(bytes[index] == byte);
        ++index;
    }
}

void shared_bodies_keep_the_wire_bytes() {
    using namespace oa::netgame;
    FeatureEventRecord event{};
    event.action = 0xfd;
    event.x = 0x1234;
    event.y = 0x00ab;
    body_keeps(event, 6, {0x0f, 0xfd, 0x34, 0x12, 0xab, 0x00});

    CobStartRecord script{};
    script.unit_index = 0x0210;
    script.function_index = -2;
    script.argument_count = 1;
    script.args[0] = 0x04030201u;
    body_keeps(script, 22, {0x10, 0x10, 0x02, 0xfe, 0xff, 0x01, 0x01, 0x02, 0x03, 0x04});

    BuilderLinkRecord link{};
    link.subject_unit_index = 0x1122;
    link.source_unit_index = 0x3344;
    body_keeps(link, 5, {0x12, 0x22, 0x11, 0x44, 0x33});

    PlayerValueRequestRecord request{};
    request.value = 0x5a;
    body_keeps(request, 2, {0x17, 0x5a});

    PlayerValueReplyRecord reply{};
    reply.value = 0xa5;
    body_keeps(reply, 2, {0x18, 0xa5});

    RejectRecord rejected{};
    rejected.player_id = 0x04030201u;
    rejected.reason = 0x7c;
    body_keeps(rejected, 6, {0x1b, 0x01, 0x02, 0x03, 0x04, 0x7c});

    DisconnectNoticeRecord left{};
    left.player_id = 0x44332211u;
    body_keeps(left, 5, {0x1c, 0x11, 0x22, 0x33, 0x44});

    MachineGroupRequestRecord group{};
    group.assign = 0x3c;
    group.player_id = 0x04030201u;
    group.same_machine_id = 0x08070605u;
    body_keeps(group, 10, {0x21, 0x3c, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08});
}

void pump_admits_the_type_byte() {
    using namespace oa::netgame;
    using namespace oa::netgame::match;
    constexpr uint32_t from_id = 7;
    constexpr uint32_t to_id = 9;
    oa::World* sender_world =
        two_seats(from_id, OA_PLAYER_STATUS_LOCAL, to_id, OA_PLAYER_STATUS_MIRRORED, 0);
    oa::World* receiver_world =
        two_seats(from_id, OA_PLAYER_STATUS_MIRRORED, to_id, OA_PLAYER_STATUS_LOCAL, 1);
    Wire wire;
    NetConnection sender_connection{};
    NetConnection receiver_connection{};
    sender_connection.packets = new PacketLayer();
    receiver_connection.packets = new PacketLayer();
    packet_layer_create(sender_connection.packets);
    packet_layer_start(sender_connection.packets, NetTransport{&wire, wire_send, nullptr});
    packet_layer_create(receiver_connection.packets);
    packet_layer_start(receiver_connection.packets, NetTransport{&wire, wire_drop, wire_receive});
    auto sender = std::make_unique<NetMatch>();
    auto receiver = std::make_unique<NetMatch>();
    Seen seen{};
    NetMatchHooks hooks{};
    hooks.context = &seen;
    hooks.record_seen = on_seen;
    net_match_begin(
        sender.get(), &sender_connection, sender_world, ReplicationSim{}, NetMatchHooks{}
    );
    net_match_begin(receiver.get(), &receiver_connection, receiver_world, ReplicationSim{}, hooks);

    // One byte: the reply's whole record. A probe would answer, and that
    // answer is reported through the same hook. The following byte is not
    // a type, so the one-byte record and the two-byte record are both required.
    const uint8_t reply[] = {static_cast<uint8_t>(RecordType::probe_reply)};
    OA_CHECK(net_match_send(sender.get(), from_id, to_id, reply, sizeof reply));
    packet_layer_flush(sender_connection.packets, 0, true);
    (void)net_match_pump(receiver.get());
    OA_CHECK(seen.count == 1);
    OA_CHECK(seen.first == static_cast<uint8_t>(RecordType::probe_reply));

    seen = {};
    const uint8_t request[] = {static_cast<uint8_t>(RecordType::player_value_request), 0};
    OA_CHECK(net_match_send(sender.get(), from_id, to_id, request, sizeof request));
    packet_layer_flush(sender_connection.packets, 0, true);
    (void)net_match_pump(receiver.get());
    OA_CHECK(seen.count == 1);
    OA_CHECK(seen.first == static_cast<uint8_t>(RecordType::player_value_request));

    seen = {};
    uint8_t outside[23]{};
    outside[0] = static_cast<uint8_t>(RecordType::unit_created);
    OA_CHECK(net_match_send(sender.get(), from_id, to_id, outside, sizeof outside));
    packet_layer_flush(sender_connection.packets, 0, true);
    (void)net_match_pump(receiver.get());
    OA_CHECK(seen.count == 0);

    delete sender_connection.packets;
    delete receiver_connection.packets;
    oa::world_destroy(sender_world);
    oa::world_destroy(receiver_world);
}

} // namespace

int main() {
    seat_wrappers_keep_the_slot();
    host_id_follows_the_setup_bit();
    designate_host_ors_the_role();
    shared_bodies_keep_the_wire_bytes();
    pump_admits_the_type_byte();
    return oa::test::check_exit_status();
}
