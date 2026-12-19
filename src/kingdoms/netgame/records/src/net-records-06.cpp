// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Local placement exchange, mana sharing and player colours.
#include "oa/kingdoms/netgame/records.hpp"

#include "oa/netgame/match_records/seats.hpp"
#include "oa/netgame/match_records/shaped.hpp"

#include <bit>

namespace oa::kingdoms::netgame::records {
namespace {
namespace match = oa::netgame::match_records;
using oa::netgame::store_u32;
using oa::netgame::load_u32;
constexpr match::SeatRules rules{0, 1, 2, 4, UINT32_MAX};
constexpr uint8_t remote = 3;
constexpr uint8_t request_colour = 0x16, assign_colour = 0x17;
constexpr uint8_t placement = 0x24, acknowledgement = 0x25, counter_type = 0x27, mana = 0x28;
constexpr uint8_t request_status = 1;
constexpr uint32_t retry_ms = 250;

/// Supplies the shared seat lookups with the current match's fields.
struct Seat {
    /// Reads the network id.
    static uint32_t id(const KingdomsPlayer& p) { return p.directplay_id; }

    /// Reads the current seat status.
    static uint8_t status(const KingdomsPlayer& p) { return p.status; }

    /// Tests occupancy independently of status.
    static uint32_t in_use(const KingdomsPlayer& p) { return p.occupied; }
};

/// Host id lookup considers every setup, including vacant seats.
struct Host {
    /// Includes the setup even before a status is assigned.
    static bool in_use(const KingdomsPlayer&) { return true; }

    /// Reads the complete mark byte.
    static uint8_t mark(const KingdomsPlayerInfo& setup) { return setup.host; }
};

/// The host locality test skips vacant statuses before testing the mark.
struct ActiveHost : Host {
    /// Includes any assigned status.
    static uint8_t in_use(const KingdomsPlayer& p) { return p.status; }
};

/// Excludes the extra seat used for a failed lookup.
std::span<KingdomsPlayer> seats(RecordSession& session) {
    return {session.game.players, OA_KINGDOMS_PLAYER_COUNT};
}

/// Resolves the host using the setup of each seat in slot order.
template <class Access>
size_t host_slot(const StatusSession& session) {
    const auto players = seats(session.delivery);
    return match::host_seat_index<KingdomsPlayer, Access, Host>(
        players, UINT8_MAX, [&](const KingdomsPlayer& p) {
            return &session.info[&p - players.data()];
        }
    );
}

/// Tests for an occupied human or computer on this machine.
bool local(const KingdomsPlayer& p) {
    return match::simulated_here<KingdomsPlayer, Seat>(p, rules);
}

/// Delivers one record under the match's current guarantee setting.
void direct(RecordSession& s, uint32_t from, uint32_t to, std::span<const uint8_t> bytes) {
    if (!s.hooks.directed)
        not_implemented("net_send_directed");
    s.hooks.directed(s.hooks.context, from, to, bytes);
}

/// Encodes a one-byte player value with the match's record number.
template <class Message>
auto colour_bytes(Message message) {
    constexpr auto length = kingdoms_record_layout().length[Message::type];
    std::array<uint8_t, length> bytes{};
    const auto error = match::encode_shaped(
        message,
        Message::type,
        length,
        bytes.data(),
        bytes.size(),
        nullptr,
        [](auto& writer, auto& body) { match::visit_fields(writer, body); }
    );
    if (error != oa::netgame::WireError::ok)
        not_implemented("colour record length");
    return bytes;
}
} // namespace

void net_send_shared_resource(
    StatusSession& s, uint8_t sender, uint8_t target, float amount, uint8_t hops
) {
    wire::ManaMessage record{mana, hops};
    store_u32(record.amount, std::bit_cast<uint32_t>(amount));
    const auto players = seats(s.delivery);
    const auto to = match::seat_id<KingdomsPlayer, Seat>(players, target, rules);
    const auto from = match::seat_id<KingdomsPlayer, Seat>(players, sender, rules);
    if (!s.hooks.guaranteed)
        not_implemented("net_send_directed_guaranteed");
    s.hooks.guaranteed(
        s.hooks.context, from, to, std::bit_cast<std::array<uint8_t, sizeof record>>(record)
    );
}

uint32_t net_send_status_handshake(StatusSession& s) {
    uint32_t complete = 1;
    const auto players = seats(s.delivery);
    for (const auto& sender : players) {
        if (!local(sender) || !sender.units_built || sender.send_block)
            continue;
        // A seat can still carry its creation index, the first slot beyond the walk.
        for (const auto& target : players) {
            if (!target.occupied || target.status != remote ||
                target.index > OA_KINGDOMS_PLAYER_COUNT)
                continue;
            const auto role =
                std::bit_cast<KingdomsNetPlayerSetup>(s.info[&target - players.data()]).role;
            const auto index = target.index;
            if ((role == OA_KINGDOMS_NET_ROLE_NAMES &&
                 (!sender.sync_flag[index] || !sender.sync_ack[index])) ||
                !sender.apply_block[index]) {
                net_send_player_status(s, sender, &target, request_status);
                complete = 0;
            }
        }
    }
    if (!s.hooks.delay)
        not_implemented("sleep_ms");
    s.hooks.delay(s.hooks.context, retry_ms);
    return complete;
}

void net_send_player_status(
    StatusSession& s, const KingdomsPlayer& sender, const KingdomsPlayer* target, uint8_t request
) {
    if (!local(sender) || sender.send_block)
        return;
    auto& record = s.outgoing;
    record.type = placement;
    record.request = request;
    store_u32(record.kills, static_cast<uint32_t>(static_cast<int16_t>(sender.kills)));
    store_u32(record.losses, static_cast<uint32_t>(static_cast<int16_t>(sender.losses)));
    store_u32(record.score, sender.score);
    store_u32(record.tick, static_cast<uint32_t>(sender.pos_tick));
    store_u32(record.units_built, sender.units_built);
    const auto bytes = std::bit_cast<std::array<uint8_t, sizeof record>>(record);
    if (!target)
        net_broadcast_record(s.delivery, sender.directplay_id, bytes);
    else if (!target->send_block)
        direct(s.delivery, sender.directplay_id, target->directplay_id, bytes);
}

void net_handle_player_status(
    StatusSession& s,
    const wire::PlayerStatus& record,
    KingdomsPlayer* sender,
    const StatusVictory& victory
) {
    if (!sender || sender->send_block || sender->index > OA_KINGDOMS_PLAYER_COUNT)
        return;
    const auto players = seats(s.delivery);
    bool held = false;
    for (const auto& seat : players)
        if (local(seat) && seat.apply_block[sender->index])
            held = true;
    if (!held) {
        sender->kills = oa::netgame::load_u16(record.kills);
        sender->losses = oa::netgame::load_u16(record.losses);
        sender->score = load_u32(record.score);
        sender->pos_tick = static_cast<int32_t>(load_u32(record.tick));
        sender->units_built = load_u32(record.units_built);
    }
    if (!record.request)
        return;
    for (auto& seat : players) {
        if (!local(seat) || seat.send_block)
            continue;
        seat.apply_block[sender->index] = 1;
        const wire::PairMessage reply{
            acknowledgement,
            request_status,
            static_cast<uint8_t>(seat.sync_flag[sender->index] != 0)
        };
        direct(
            s.delivery,
            seat.directplay_id,
            sender->directplay_id,
            std::bit_cast<std::array<uint8_t, sizeof reply>>(reply)
        );
        if (!sim::scenario::victory::sim_handle_game_end_check(
                victory.controller, victory.mission, s.delivery.game, victory.seats, victory.hooks
            ) &&
            !seat.sync_flag[sender->index])
            net_send_player_status(s, seat, sender, request_status);
    }
}

void net_send_shared_dword(RecordSession& session, uint32_t& counter) {
    wire::SharedCounter record{counter_type};
    store_u32(record.counter, counter);
    const auto from = match::seat_id<KingdomsPlayer, Seat>(seats(session), 0, rules);
    net_broadcast_record(session, from, std::bit_cast<std::array<uint8_t, sizeof record>>(record));
    ++counter;
}

uint32_t net_check_join_version(const StatusSession& s) {
    return local(s.delivery.game.players[host_slot<ActiveHost>(s)]);
}

void net_send_colour(RecordSession& session, const KingdomsPlayer* target, uint8_t colour) {
    const auto bytes = colour_bytes(match::PlayerValueReply<assign_colour>{colour});
    const auto to =
        target ? match::seat_id<KingdomsPlayer, Seat>({target, 1}, 0, rules) : rules.absent_id;
    const auto from = match::first_id_with_status<KingdomsPlayer, Seat>(
        seats(session), rules.status_local, rules
    );
    direct(session, from, to, bytes);
}

void net_send_colour_request(StatusSession& s, uint32_t sender, uint8_t colour) {
    const auto bytes = colour_bytes(match::PlayerValueRequest<request_colour>{colour});
    const auto to =
        match::seat_id<KingdomsPlayer, Seat>(seats(s.delivery), host_slot<Host>(s), rules);
    if (to == rules.absent_id)
        net_broadcast_record(s.delivery, sender, bytes);
    else
        direct(s.delivery, sender, to, bytes);
}

} // namespace oa::kingdoms::netgame::records
