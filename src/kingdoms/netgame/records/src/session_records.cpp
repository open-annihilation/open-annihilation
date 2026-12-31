// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Match traffic between local, computer and mirrored seats.
#include "oa/kingdoms/netgame/records.hpp"

#include "oa/kingdoms/sim/combat/announcements.hpp"
#include "oa/kingdoms/sim/core/seats.hpp"
#include "oa/kingdoms/sim/map/paths.hpp"
#include "oa/kingdoms/sim/movement/carry_links.hpp"
#include "oa/netgame/match_records/admission.hpp"
#include "oa/netgame/match_records/seats.hpp"
#include "oa/netgame/match_records/shaped.hpp"

#include <algorithm>
#include <bit>
#include <cstring>

namespace oa::kingdoms::netgame::records {
namespace {
namespace shared = oa::netgame::match_records;
using namespace sim::core::seats;
using oa::netgame::load_u16;
using oa::netgame::load_u32;
using oa::netgame::store_u16;
using oa::netgame::store_u32;
using Bytes = std::span<const uint8_t>;
constexpr auto layout = kingdoms_record_layout();
constexpr uint8_t seats = OA_KINGDOMS_PLAYER_COUNT;
constexpr int32_t playing = 3;
constexpr unsigned turn_shift = 8;

/// Require each service at its first use.
template <class T>
T need(T fn, const char* name) {
    if (!fn)
        not_implemented(name);
    return fn;
}

/// Leave the spare record out of seat searches.
std::span<KingdomsPlayer> players(Session& s) {
    return {s.game.players, seats};
}

/// Find the first seat answering to an id.
KingdomsPlayer* find(Session& s, uint32_t id) {
    return shared::seat_of_id<KingdomsPlayer, SeatAccess>(players(s), id, seat_rules);
}

/// Resolve an id, including the spare record on a miss.
size_t index_of(Session& s, uint32_t id) {
    return shared::seat_index_of<KingdomsPlayer, SeatAccess>(players(s), id, seat_rules);
}

/// Read the setup block corresponding to a match seat.
KingdomsPlayerInfo& info(Session& s, const KingdomsPlayer& p) {
    return s.info[&p - s.game.players];
}

/// Read the network role of the setup block.
uint8_t role(const KingdomsPlayerInfo& setup_block) {
    return std::bit_cast<KingdomsNetPlayerSetup>(setup_block).role;
}

/// Test whether this machine simulates a seat.
bool here(const KingdomsPlayer& p) {
    return shared::simulated_here<KingdomsPlayer, SeatAccess>(p, seat_rules);
}

/// Test whether a seat can receive records.
bool active(const KingdomsPlayer& p) {
    return (here(p) || (p.occupied && p.status == status_remote)) && p.index != seats;
}

/// Resolve the one-based seat reference a unit holds.
const KingdomsPlayer& owner(Session& s, const KingdomsUnit& u) {
    if (!u.seat || u.seat > OA_KINGDOMS_PLAYER_RECORD_COUNT)
        not_implemented("unit seat");
    return s.game.players[u.seat - 1];
}

/// Resolve the nonzero slot within the match's inclusive unit window.
KingdomsUnit* live(Session& s, uint16_t slot) {
    if (!slot || slot >= s.world.unit_count)
        return nullptr;
    auto& u = s.world.units[slot];
    return (u.flags & OA_KINGDOMS_UNIT_ALIVE) ? &u : nullptr;
}

/// Take a complete outgoing record from the shared buffer.
std::span<uint8_t> outgoing(Session& s, uint8_t type) {
    const auto length = layout.length[type];
    if (s.packet.size() < length)
        not_implemented("session packet capacity");
    auto data = s.packet.first(length);
    data.front() = type;
    return data;
}

/// Copy one size-checked group of wire fields without assuming its alignment.
template <class T>
T read_record(Bytes bytes) {
    T r{};
    std::memcpy(&r, bytes.data(), sizeof r);
    return r;
}

/// Encode a shared record with the Kingdoms type and size.
template <class T>
auto encode(T r) {
    std::array<uint8_t, layout.length[T::type]> bytes{};
    const auto error = shared::encode_shaped(
        r,
        T::type,
        layout.length[T::type],
        bytes.data(),
        bytes.size(),
        nullptr,
        [](auto& visitor, auto& body) { shared::visit_fields(visitor, body); }
    );
    if (error != oa::netgame::WireError::ok)
        not_implemented("session record length");
    return bytes;
}

/// Read an admitted shared record with its Kingdoms type.
template <class T>
T decode(Bytes bytes) {
    T r{};
    const auto error = shared::decode_shaped(
        bytes.data(),
        bytes.size(),
        T::type,
        layout.length[T::type],
        &r,
        [](auto& visitor, auto& body) { shared::visit_fields(visitor, body); }
    );
    if (error != oa::netgame::WireError::ok)
        not_implemented("session record shape");
    return r;
}

/// Send from one seat to all peers.
uint32_t broadcast(Session& s, uint32_t from, Bytes bytes, Delivery mode = Delivery::normal) {
    return need(s.hooks.broadcast, "net_broadcast_record")(s.hooks.context, from, bytes, mode);
}

/// Send from one seat to another.
uint32_t
direct(Session& s, uint32_t from, uint32_t to, Bytes bytes, Delivery mode = Delivery::normal) {
    return need(s.hooks.direct, "net_send_directed")(s.hooks.context, from, to, bytes, mode);
}

/// Read the first human id even before the seat becomes occupied.
uint32_t local_id(Session& s) {
    return shared::first_id_with_status<KingdomsPlayer, SeatAccess>(
        players(s), status_local, seat_rules
    );
}

/// Count whole milliseconds, wrapping at the clock word.
uint32_t milliseconds(Session& s) {
    const double time = need(s.hooks.seconds, "seconds")(s.hooks.context);
    return static_cast<uint32_t>(static_cast<int64_t>(time * OA_KINGDOMS_NET_CLOCK_SCALE));
}

/// Check the full size and type before reading a standalone record.
bool valid(Session& s, Bytes b, uint8_t type) {
    if (b.size() == layout.length[type] && b.front() == type)
        return true;
    ++s.malformed;
    return false;
}
} // namespace

uint32_t net_send_disconnect(Session& s, uint32_t id) {
    const auto i = index_of(s, id);
    if (i == seats)
        return 0;
    auto bytes = outgoing(s, record_type::disconnect);
    const auto notice = encode(shared::DisconnectNotice<record_type::disconnect>{id});
    std::copy(notice.begin(), notice.end(), bytes.begin());
    const auto& p = s.game.players[i];
    constexpr uint8_t retain_local = 1, force_drop = 2;
    if ((p.occupied && p.status == status_remote) || !(s.game.loaded_gate & retain_local) ||
        (s.game.loaded_gate & force_drop))
        need(s.hooks.drop, "drop")(s.hooks.context, id);
    return broadcast(s, s.game.players[s.game.local_seat].directplay_id, bytes);
}

uint32_t net_apply_alliance(Session& s, uint32_t first, uint32_t second, uint8_t value) {
    auto* a = find(s, first);
    auto* b = find(s, second);
    if (!a || !b || a->index > seats || b->index > seats)
        return 0;
    using sim::core::phases::second_alliance_row;
    uint32_t result = 0;
    if (here(*a)) {
        a->allied[b->index] = value;
        if (b->occupied &&
            (b->status == status_computer ||
             (b->status == status_remote && role(info(s, *b)) == OA_KINGDOMS_NET_ROLE_NO_LOBBY)))
            second_alliance_row(*a).allied[b->index] = value;
        result = 1;
    }
    if (here(*b)) {
        second_alliance_row(*b).allied[a->index] = value;
        if (b->status == status_computer)
            b->allied[a->index] = value;
        result = 1;
    } else if (b->occupied && b->status == status_remote) {
        result = net_send_alliance(s, first, second, value);
    }
    constexpr int32_t network_mission = 3, alliance_changed = 4;
    constexpr uint8_t both_lists = 3;
    if (need(s.world.mission, "mission")->kind == network_mission)
        need(s.hooks.update, "update")(s.hooks.context, alliance_changed, both_lists);
    return result;
}

uint32_t net_send_alliance(Session& s, uint32_t first, uint32_t second, uint8_t value) {
    wire::AllianceMessage message{record_type::alliance, {}, {}, value};
    store_u32(message.first, first);
    store_u32(message.second, second);
    auto bytes = outgoing(s, record_type::alliance);
    std::memcpy(bytes.data(), &message, sizeof message);
    const auto result = direct(s, first, second, bytes);
    if (s.queued)
        need(s.hooks.flush, "flush")(s.hooks.context, 1);
    return result;
}

void sim_designate_highest_slot(Session& s) {
    const auto i = shared::highest_id_seat_index<KingdomsPlayer, SeatAccess>(
        players(s), status_remote, status_local
    );
    const uint32_t id = i == seats ? 0 : s.game.players[i].directplay_id;
    if (auto* p = find(s, id))
        info(s, *p).host = 1;
}

uint32_t net_send_reject(Session& s, uint32_t id, uint8_t reason) {
    auto* p = find(s, id);
    if (!p)
        return 0;
    auto bytes = outgoing(s, record_type::reject);
    const auto write = [&](uint32_t target) {
        const auto message = encode(shared::Reject<record_type::reject>{target, reason});
        std::copy(message.begin(), message.end(), bytes.begin());
    };
    write(seat_rules.absent_id);
    const auto send = [&](uint32_t target) {
        write(target);
        return broadcast(
            s,
            shared::first_machine_player_id<KingdomsPlayer, SeatAccess>(players(s), seat_rules),
            bytes
        );
    };
    const auto drop = [&](uint32_t target) { need(s.hooks.drop, "drop")(s.hooks.context, target); };
    uint32_t result = 0;
    if (here(*p) && !p->send_block) {
        if (p->status == status_local) {
            for (auto& q : players(s)) {
                if (!here(q))
                    continue;
                send(q.directplay_id);
                // Each announcement clears the original seat, even for a computer.
                drop(p->directplay_id);
                q.send_block = reason;
            }
        } else {
            send(p->directplay_id);
            drop(p->directplay_id);
        }
        result = 1;
    } else if (p->occupied && p->status == status_remote && !p->send_block) {
        result = send(id);
        if (p->occupied && p->status == status_remote &&
            role(info(s, *p)) == OA_KINGDOMS_NET_ROLE_NAMES) {
            const auto group = static_cast<uint8_t>(p->group);
            for (auto& q : players(s)) {
                if (q.group != group)
                    continue;
                drop(q.directplay_id);
                q.send_block = reason;
            }
        } else
            drop(p->directplay_id);
    }
    p->send_block = reason;
    return result;
}

void net_send_chat(Session& s, const KingdomsPlayer& to, std::string_view text) {
    auto bytes = outgoing(s, record_type::chat);
    const auto count = std::min(
        text.find('\0'), std::min(text.size(), size_t{OA_KINGDOMS_MESSAGE_TEXT_BYTES - 1})
    );
    if (count)
        std::memmove(bytes.data() + 1, text.data(), count);
    bytes[1 + count] = 0;
    direct(s, local_id(s), to.directplay_id, bytes);
}

void net_send_unit_spawn(Session& s, const KingdomsUnit& u) {
    using sim::core::units::UnitSpawnMessage;
    constexpr uint32_t spawn_mask = 3;
    s.spawn_flags = (s.spawn_flags & ~spawn_mask) | (u.flags & spawn_mask);
    std::array<uint8_t, sizeof(UnitSpawnMessage)> bytes{record_type::spawn};
    auto* out = bytes.data();
    store_u16(out + offsetof(UnitSpawnMessage, type), u.type_index);
    store_u16(out + offsetof(UnitSpawnMessage, slot), u.slot_index);
    store_u32(out + offsetof(UnitSpawnMessage, pos_x), u.pos_x);
    store_u32(out + offsetof(UnitSpawnMessage, pos_y), u.pos_y);
    store_u32(out + offsetof(UnitSpawnMessage, pos_z), u.pos_z);
    store_u16(out + offsetof(UnitSpawnMessage, bank), u.bank);
    store_u16(out + offsetof(UnitSpawnMessage, heading), u.heading);
    store_u16(out + offsetof(UnitSpawnMessage, pitch), u.pitch);
    store_u32(out + offsetof(UnitSpawnMessage, speed), u.speed_limit);
    store_u32(out + offsetof(UnitSpawnMessage, flag_bits), s.spawn_flags);
    broadcast(s, owner(s, u).directplay_id, bytes);
}

void net_send_build_complete(Session& s, const KingdomsUnit& source, const KingdomsUnit& subject) {
    broadcast(
        s,
        owner(s, source).directplay_id,
        encode(shared::BuilderLink<record_type::completion>{subject.slot_index, source.slot_index})
    );
}

uint32_t net_send_feature_event(
    Session& s, uint32_t sender, const shared::FeatureEvent<record_type::feature>& event
) {
    return broadcast(s, sender, encode(event));
}

uint32_t net_send_script_call(
    Session& s, const KingdomsUnit& u, int16_t function, uint8_t count, std::array<uint32_t, 4> args
) {
    if (!(s.game.send_enable & OA_KINGDOMS_SEND_ENABLE) && !s.world.record_local)
        return 0;
    const shared::CobStart<record_type::script> record{
        u.slot_index, function, count, {args[0], args[1], args[2], args[3]}
    };
    return broadcast(s, owner(s, u).directplay_id, encode(record));
}

namespace {
/// Only an occupied mirror suppresses a live unit's announcement.
const KingdomsPlayer* announcing(Session& s, const KingdomsUnit& u) {
    if (!(s.game.send_enable & OA_KINGDOMS_SEND_ENABLE) && !s.world.record_local)
        return nullptr;
    const auto& p = owner(s, u);
    if ((p.occupied && p.status == status_remote) || !(u.flags & OA_KINGDOMS_UNIT_ALIVE))
        return nullptr;
    return &p;
}

/// Copy a message whose multi-byte fields are already in wire order.
template <class T>
auto packet_bytes(const T& r) {
    return std::bit_cast<std::array<uint8_t, sizeof(T)>>(r);
}
} // namespace

void net_send_aim(
    Session& s, const KingdomsUnit& u, uint32_t heading, uint32_t pitch, uint8_t slot
) {
    if (auto* p = announcing(s, u)) {
        wire::AimMessage r{
            record_type::aim,
            {},
            static_cast<uint8_t>(heading >> turn_shift),
            static_cast<uint8_t>(pitch >> turn_shift),
            slot
        };
        store_u16(r.unit, u.slot_index);
        broadcast(s, p->directplay_id, packet_bytes(r));
    }
}

void net_send_fire(Session& s, const KingdomsUnit& u, uint8_t slot) {
    if (auto* p = announcing(s, u)) {
        wire::FireMessage r{record_type::fire, {}, slot};
        store_u16(r.unit, u.slot_index);
        broadcast(s, p->directplay_id, packet_bytes(r));
    }
}

void net_handle_aim(Session& s, Bytes bytes) {
    if (!valid(s, bytes, record_type::aim))
        return;
    const auto r = read_record<wire::AimMessage>(bytes);
    if (auto* u = live(s, load_u16(r.unit)))
        need(s.scripts.start_named_script, "start_named_script")(
            s.scripts.context,
            u->script,
            "AimWeapon",
            0,
            1,
            3,
            r.heading << turn_shift,
            r.pitch << turn_shift,
            r.slot,
            0
        );
}

void net_handle_fire(Session& s, Bytes bytes) {
    if (!valid(s, bytes, record_type::fire))
        return;
    const auto r = read_record<wire::FireMessage>(bytes);
    if (auto* u = live(s, load_u16(r.unit)))
        need(s.scripts.start_named_script, "start_named_script")(
            s.scripts.context, u->script, "FireWeapon", 0, 1, 1, r.slot, 0, 0, 0
        );
}

void net_send_ping(Session& s) {
    const auto now = need(s.hooks.tick, "tick")(s.hooks.context);
    if (static_cast<int32_t>(now - s.game.ping_stamp) <= OA_KINGDOMS_NET_PING_STEP)
        return;
    s.game.ping_stamp += OA_KINGDOMS_NET_PING_STEP;
    constexpr uint8_t unset_colour = 255;
    for (auto& p : players(s)) {
        if (!here(p))
            continue;
        wire::ClockMessage r{record_type::ping};
        store_u32(r.time, milliseconds(s));
        broadcast(s, p.directplay_id, packet_bytes(r), Delivery::unguaranteed);
        if (info(s, p).colour == unset_colour)
            need(s.hooks.colour, "colour")(s.hooks.context, p, 0);
    }
}

void net_handle_ping(Session& s, uint32_t sender, std::span<uint8_t> bytes) {
    if (!valid(s, bytes, record_type::ping))
        return;
    auto r = read_record<wire::ClockMessage>(bytes);
    const auto id = load_u32(r.id);
    if (!id) {
        store_u32(r.id, sender);
        std::memcpy(bytes.data(), &r, sizeof r);
        direct(s, s.network.receive_to, sender, bytes, Delivery::unguaranteed);
    } else if (here(s.game.players[index_of(s, id)])) {
        auto& peer = s.game.players[index_of(s, s.network.receive_from)];
        peer.clock_delta = static_cast<int32_t>(milliseconds(s) - load_u32(r.time));
    }
}

namespace {
constexpr int32_t loading = 1, joining = 2;
constexpr uint8_t invalid_peer = 6, chat_channel = 8, leave_channel = 4;

/// Find the first active role with a host mark.
size_t host_index(Session& s) {
    constexpr uint8_t whole_byte = 255;
    return shared::host_seat_index<KingdomsPlayer, HostAccess, HostAccess>(
        players(s), whole_byte, [&](const KingdomsPlayer& p) { return &info(s, p); }
    );
}

/// Apply a machine assignment and announce the nonzero group from the host.
void assign_group(Session& s, Bytes bytes) {
    auto request = decode<shared::MachineGroupRequest<record_type::group_request>>(bytes);
    auto* p = find(s, request.player_id);
    auto* same = find(s, request.same_machine_id);
    if (!here(s.game.players[host_index(s)]) || !p)
        return;
    wire::GroupReply reply{record_type::group_reply};
    store_u32(reply.id, p->directplay_id);
    if (request.assign) {
        if (same) {
            if (!active(*same))
                return;
            reply.group = static_cast<uint8_t>(same->group);
        } else {
            if (p->group)
                return;
            reply.group = need(s.hooks.free_group, "free_group")(s.hooks.context);
        }
        if (reply.group)
            p->group = reply.group;
    } else
        reply.group = static_cast<uint8_t>(p->group);
    if (!reply.group)
        return;
    broadcast(s, net_setup_host_id(s), packet_bytes(reply));
}

/// Apply the ten seat marks and send the receiving seat's acknowledgement.
void apply_roster(Session& s, Bytes bytes, const KingdomsPlayer& from, const KingdomsPlayer& to) {
    const auto r = read_record<wire::RosterMessage>(bytes);
    for (const auto& entry : r.players) {
        if (auto* p = find(s, load_u32(entry.id)))
            p->roster_flag = entry.start;
    }
    wire::RosterAck reply{record_type::roster_reply};
    store_u32(reply.id, to.directplay_id);
    direct(s, to.directplay_id, from.directplay_id, packet_bytes(reply));
}

/// Add mana up to capacity, returning any positive excess to the previous seat.
void apply_share(Session& s, uint8_t from, uint8_t to, Bytes bytes) {
    const auto r = read_record<wire::ManaMessage>(bytes);
    const auto hops = r.hops;
    double amount = std::bit_cast<float>(load_u32(r.amount));
    const auto& p = s.game.players[to];
    if ((p.unit_limit || !p.units_built) && !(s.info[to].flags_hi & OA_KINGDOMS_INFO_HI_OPEN)) {
        if (!s.world.pools || to >= s.world.pool_count) {
            ++s.malformed;
            return;
        }
        auto& pool = s.world.pools[to];
        const double room = static_cast<double>(pool.cap) - pool.level;
        if (room >= amount) {
            pool.level = static_cast<float>(amount + pool.level);
            if (s.gifts_count)
                pool.total = amount + pool.total;
            return;
        }
        pool.level = static_cast<float>(room + pool.level);
        if (s.gifts_count)
            pool.total = room + pool.total;
        amount -= room;
    }
    if (amount > 0 && hops)
        need(s.hooks.share, "net_send_shared_resource")(
            s.hooks.context, to, from, static_cast<float>(amount), static_cast<uint8_t>(hops - 1)
        );
}

/// Apply a departure while the session's message buffer is still current.
void leave(Session& s, KingdomsPlayer& p) {
    auto& h = s.hooks;
    auto* c = h.context;
    const auto phase = s.game.match_phase;
    const bool host_lost = phase != playing && info(s, p).host && p.status == status_remote;
    constexpr uint8_t departed = 1, missing_host = 10;
    net_send_reject(s, p.directplay_id, departed);
    if (host_lost)
        net_send_reject(s, s.game.players[s.game.local_seat].directplay_id, missing_host);
    need(h.set_status, "set_status")(c, p, 0);
    if (host_lost) {
        h.set_status(c, s.game.players[s.game.local_seat], 0);
    } else if (phase == loading || phase == joining) {
        need(h.message_lock, "message_lock")(c, true);
        const auto peers = std::count_if(players(s).begin(), players(s).end(), [](const auto& q) {
            return q.occupied && q.status == status_remote;
        });
        if (!peers)
            need(h.connection_notice, "connection_notice")(c, true);
        need(h.connection_notice, "connection_notice")(c, false);
        h.message_lock(c, false);
    }
    if (s.info[s.game.local_seat].host)
        need(h.refresh, "refresh")(c);
}

/// Apply session-manager notifications. Embedded references are resolved by receive.
void system_message(Session& s, Bytes b, const SessionNotice& notice) {
    constexpr uint32_t create = 3, destroy = 5, player_data = 0x102, player_name = 0x103,
                       descriptor = 0x104, player_kind = 1;
    constexpr uint8_t wrong_version = 8, invalid_setup = 9;
    auto& h = s.hooks;
    auto* c = h.context;
    if (b.size() < sizeof(uint32_t)) {
        ++s.malformed;
        return;
    }
    const auto event = load_u32(b.data());
    if (event == descriptor) {
        constexpr auto length = OA_KINGDOMS_NET_DESC_BYTES;
        if (b.size() < sizeof(event) + length) {
            ++s.malformed;
            return;
        }
        if (host_index(s) != s.game.local_seat) {
            auto* out = reinterpret_cast<uint8_t*>(&s.network);
            std::memcpy(
                out + offsetof(KingdomsNetSession, desc_size), b.data() + sizeof(event), length
            );
        }
        return;
    }
    if (event != create && event != destroy && event != player_data && event != player_name)
        return;
    const size_t required = event == player_name   ? sizeof(wire::SessionEvent)
                            : event == create      ? offsetof(wire::SessionEvent, name)
                            : event == player_data ? offsetof(wire::SessionEvent, join)
                                                   : offsetof(wire::SessionEvent, setup);
    if (b.size() < required) {
        ++s.malformed;
        return;
    }
    wire::SessionEvent r{};
    std::memcpy(&r, b.data(), required);
    const auto id = load_u32(r.id);
    auto& me = s.info[s.game.local_seat];
    if (event == create) {
        if (need(h.join, "join")(c, id) && here(s.game.players[host_index(s)])) {
            if (me.flags_hi & OA_KINGDOMS_INFO_HI_HOST) {
                net_send_reject(s, id, OA_KINGDOMS_NET_SETUP_REJECT);
            } else {
                const auto size = load_u32(r.length);
                if (size == sizeof(wire::JoinData) && notice.join_data.size() < size) {
                    ++s.malformed;
                    return;
                }
                if (size != sizeof(wire::JoinData) ||
                    static_cast<int16_t>(
                        load_u16(read_record<wire::JoinData>(notice.join_data).version)
                    ) != need(h.version, "version")(c))
                    net_send_reject(s, id, wrong_version);
            }
        }
        return;
    }
    if (load_u32(r.kind) != player_kind)
        return;
    if (event == player_data) {
        KingdomsPlayer temporary{};
        need(h.create_seat, "create_seat")(c, temporary);
        if (auto* p = find(s, id)) {
            if (!notice.setup)
                ++s.malformed;
            else {
                info(s, *p) = *notice.setup;
                if (host_index(s) == s.game.local_seat &&
                    !(me.flags & OA_KINGDOMS_INFO_LOW_OPTION) &&
                    (notice.setup->flags_hi & OA_KINGDOMS_INFO_HI_OPEN))
                    net_send_reject(s, p->directplay_id, invalid_setup);
            }
        }
        need(h.destroy_seat, "destroy_seat")(c, temporary);
    } else if (auto* p = find(s, id)) {
        if (event == player_name) {
            const auto count =
                std::min({sizeof p->name, notice.name.size(), notice.name.find('\0')});
            if (count)
                std::memmove(p->name, notice.name.data(), count);
            std::memset(p->name + count, 0, sizeof p->name - count);
        } else if (active(*p))
            leave(s, *p);
    }
}

/// Bound a text field to the record even when the sender omitted its terminator.
std::string_view text_field(Bytes b) {
    const std::string_view text(reinterpret_cast<const char*>(b.data()), b.size());
    return text.substr(0, text.find('\0'));
}

/// Read a placement message in field order.
sim::core::units::UnitSpawnMessage spawn_message(Bytes b) {
    using R = sim::core::units::UnitSpawnMessage;
    const auto* p = b.data();
    return {
        p[0],
        load_u16(p + offsetof(R, type)),
        load_u16(p + offsetof(R, slot)),
        static_cast<int32_t>(load_u32(p + offsetof(R, pos_x))),
        static_cast<int32_t>(load_u32(p + offsetof(R, pos_y))),
        static_cast<int32_t>(load_u32(p + offsetof(R, pos_z))),
        load_u16(p + offsetof(R, bank)),
        load_u16(p + offsetof(R, heading)),
        load_u16(p + offsetof(R, pitch)),
        static_cast<int32_t>(load_u32(p + offsetof(R, speed))),
        load_u32(p + offsetof(R, flag_bits))
    };
}

/// Apply a complete record to the receiving seat.
void dispatch(Session& s, std::span<uint8_t> b, uint8_t from, uint8_t to) {
    auto& h = s.hooks;
    auto* c = h.context;
    auto& a = s.game.players[from];
    auto& z = s.game.players[to];
    const auto* data = b.data();
    const auto* body = data + 1;
    const auto type = b.front();
    switch (type) {
    case record_type::ping:
        net_handle_ping(s, a.directplay_id, b);
        break;
    case record_type::chat:
        if (z.status == status_local)
            need(h.chat, "chat")(c, text_field(b.subspan(1)), chat_channel, 0, from);
        break;
    case record_type::spawn:
        (void)need(h.spawn_unit, "net_handle_unit_spawn")(s.world, from, spawn_message(b));
        break;
    case record_type::carry:
        need(h.carry, "net_handle_carry_link")(
            *need(s.links, "carry links"), read_record<KingdomsCarryRecord>(b), 1
        );
        break;
    case record_type::hit: {
        using R = sim::combat::HitRecord;
        const R r{
            type,
            load_u16(data + offsetof(R, target)),
            load_u16(data + offsetof(R, source)),
            static_cast<int16_t>(load_u16(data + offsetof(R, amount))),
            data[offsetof(R, direction)],
            data[offsetof(R, kind)]
        };
        need(h.hit, "hit")(c, r);
        break;
    }
    case record_type::death: {
        using R = sim::core::pool::KillRecord;
        const R r{
            type,
            load_u16(data + offsetof(R, slot)),
            load_u32(data + offsetof(R, credit_word)),
            load_u16(data + offsetof(R, killer_slot)),
            static_cast<int8_t>(data[offsetof(R, severity)]),
            data[offsetof(R, wreck)]
        };
        need(h.kill, "net_handle_unit_death")(s.world, r, 0, *need(s.death, "death"));
        break;
    }
    case record_type::unit_name: {
        const auto r = read_record<wire::UnitNameMessage>(b);
        if (auto* u = live(s, load_u16(r.unit)))
            need(h.rename, "rename")(c, *u, text_field(r.text), 0);
        break;
    }
    case record_type::projectile: {
        using R = sim::combat::ProjectileNotice;
        const R r{
            type,
            static_cast<int16_t>(load_u16(data + offsetof(R, x))),
            static_cast<int16_t>(load_u16(data + offsetof(R, y))),
            static_cast<int16_t>(load_u16(data + offsetof(R, z))),
            data[offsetof(R, aim_a)],
            data[offsetof(R, aim_b)],
            load_u16(data + offsetof(R, shooter)),
            load_u16(data + offsetof(R, target)),
            data[offsetof(R, weapon_index)]
        };
        sim::combat::net_handle_projectile(0, r, *need(s.world.shots, "shots"));
        break;
    }
    case record_type::feature: {
        constexpr uint8_t apply = 1, remove = 2, restore = 3;
        auto r = decode<shared::FeatureEvent<record_type::feature>>(b);
        if (r.action == apply || r.action == restore)
            need(h.tile, "tile")(c, r.x, r.y, r.action == restore);
        else if (r.action == remove)
            need(h.remove_tile, "remove_tile")(c, r.x, r.y, 1);
        break;
    }
    case record_type::tile_damage: {
        auto r = read_record<wire::TileDamage>(b);
        const auto x = load_u16(r.x), z_cell = load_u16(r.z);
        const auto* plot = sim::map::map_plot_cell(s.game, s.world.plots, x, z_cell);
        need(h.damage, "damage")(c, plot, x, z_cell, load_u16(r.amount), r.kind);
        break;
    }
    case record_type::script: {
        const auto r = decode<shared::CobStart<record_type::script>>(b);
        if (auto* u = live(s, r.unit_index))
            need(h.script, "script")(
                c, u->script, r.function_index, 0, 1, r.argument_count, std::to_array(r.args)
            );
        break;
    }
    case record_type::aim:
        net_handle_aim(s, b);
        break;
    case record_type::fire:
        net_handle_fire(s, b);
        break;
    case record_type::activity: {
        if (auto* u = live(s, load_u16(body))) {
            auto& hooks = *need(s.world.activity, "activity");
            const auto mask = b.back();
            const auto apply = need(h.activity, "net_send_unit_activity");
            apply(*u, mask, 1, hooks);
            apply(*u, static_cast<uint8_t>(~mask), 0, hooks);
        }
        break;
    }
    case record_type::completion: {
        const auto r = decode<shared::BuilderLink<record_type::completion>>(b);
        auto* subject = live(s, r.subject_unit_index);
        auto* source = live(s, r.source_unit_index);
        if (subject)
            need(h.builder, "builder")(c, source, *subject, 1);
        break;
    }
    case record_type::conversion: {
        const auto r = read_record<wire::ConvertMessage>(b);
        if (auto* u = live(s, load_u16(r.unit))) {
            auto* p = find(s, load_u32(r.new_owner));
            if (p && here(*p))
                need(h.convert, "convert")(c, *u, *p, b);
        }
        break;
    }
    case record_type::loaded:
        if (s.game.loaded_gate & OA_KINGDOMS_LOADED_GATE_BIT)
            s.game.loaded_ack[from] = 1;
        break;
    case record_type::team:
        need(h.team, "team")(c, z, from, *body);
        break;
    case record_type::colour_request:
        if (s.info[s.game.local_seat].host)
            need(h.colour, "colour")(
                c,
                a,
                static_cast<int8_t>(
                    decode<shared::PlayerValueRequest<record_type::colour_request>>(b).value
                )
            );
        break;
    case record_type::colour_reply:
        s.info[to].colour = decode<shared::PlayerValueReply<record_type::colour_reply>>(b).value;
        if (to == s.game.local_seat)
            net_send_player_setup(s);
        break;
    case record_type::speed: {
        const auto r = read_record<wire::PairMessage>(b);
        if (r.first)
            need(h.speed, "speed")(c, r.second, 0);
        else
            s.game.pause_bit = static_cast<uint16_t>(
                (s.game.pause_bit & ~OA_KINGDOMS_PAUSE_BIT) | (r.second & OA_KINGDOMS_PAUSE_BIT)
            );
        break;
    }
    case record_type::reject: {
        const auto r = decode<shared::Reject<record_type::reject>>(b);
        if (auto* p = find(s, r.player_id))
            net_send_reject(s, p->directplay_id, r.reason);
        break;
    }
    case record_type::disconnect: {
        const auto id = decode<shared::DisconnectNotice<record_type::disconnect>>(b).player_id;
        if (auto* p = find(s, id)) {
            const auto text = need(h.notice_text, "notice_text")(c, *p, false);
            need(h.chat, "chat")(c, text, leave_channel, 0, from);
            net_send_disconnect(s, id);
            if (load_u32(body) == local_id(s))
                s.game.link_flags = static_cast<uint16_t>(
                    (s.game.link_flags | OA_KINGDOMS_LINK_LOCAL_LOST) & ~OA_KINGDOMS_LINK_CLEARED
                );
        }
        break;
    }
    case record_type::frame_range:
        // Forwarded frame ranges have no effect, even with a queue.
        break;
    case record_type::roster:
        apply_roster(s, b, a, z);
        break;
    case record_type::roster_reply: {
        const auto index = index_of(s, load_u32(body));
        if (index != seats)
            s.game.roster_ack[index] = 1;
        break;
    }
    case record_type::player_setup:
        std::memcpy(&s.info[from], body, sizeof(KingdomsPlayerInfo));
        need(h.groups, "groups")(c);
        break;
    case record_type::group_request:
        assign_group(s, b);
        break;
    case record_type::group_reply: {
        const auto r = read_record<wire::GroupReply>(b);
        if (auto* p = find(s, load_u32(r.id)))
            p->group = r.group;
        break;
    }
    case record_type::alliance: {
        const auto r = read_record<wire::AllianceMessage>(b);
        const auto first = load_u32(r.first), second = load_u32(r.second);
        auto* offer = find(s, first);
        auto* recipient = find(s, second);
        if (offer && recipient) {
            constexpr int32_t priority = 7, volume = 127;
            need(h.alliance_sound, "alliance_sound")(c, priority, 0, volume);
            if (here(*recipient))
                net_apply_alliance(s, first, second, r.value);
            if (offer->index <= seats && recipient->index <= seats)
                s.game.players[offer->index].allied[recipient->index] = r.value;
        }
        break;
    }
    case record_type::mismatch:
        if (auto* p = find(s, load_u32(body))) {
            constexpr int repeats = 12;
            const auto text = need(h.notice_text, "notice_text")(c, *p, true);
            for (int i = 0; i < repeats; ++i)
                need(h.chat, "chat")(c, text, chat_channel, 0, p->index);
        }
        break;
    case record_type::player_status:
        need(h.placement, "placement")(c, b, a);
        break;
    case record_type::player_status_reply: {
        const auto r = read_record<wire::PairMessage>(b);
        if (r.first) {
            z.sync_flag[from] = 1;
            if (r.second)
                z.sync_ack[from] = 1;
        }
        break;
    }
    case record_type::load_state: {
        const auto r = read_record<wire::LoadMessage>(b);
        a.load_state = r.progress;
        a.load_flag = static_cast<uint16_t>(
            (a.load_flag & ~OA_KINGDOMS_LOAD_MARK) | (r.ready & OA_KINGDOMS_LOAD_MARK)
        );
        break;
    }
    case record_type::shared_counter:
        s.counter = load_u32(body);
        break;
    case record_type::mana:
        apply_share(s, from, to, b);
        break;
    case record_type::unit_position: {
        const auto r = read_record<wire::MoveMessage>(b);
        if (auto* u = live(s, load_u16(r.unit)))
            need(h.move_unit, "sim_move_unit_cell")(
                *u,
                static_cast<int32_t>(load_u32(r.x)),
                static_cast<int32_t>(load_u32(r.y)),
                static_cast<int32_t>(load_u32(r.z)),
                1,
                s.world.map,
                s.world.footprint
            );
        break;
    }
    case record_type::finish:
        need(h.finish, "finish")(c, to, *body != 0);
        break;
    case record_type::unit_state:
        need(h.state, "state")(c, a, b);
        break;
    case record_type::unit_names:
        if (z.status == status_local)
            need(h.names, "names")(c, b, from);
        break;
    case record_type::file_transfer:
        if (z.status == status_local)
            need(h.file, "file")(c, b, from);
        break;
    }
}

/// Check the published length, including the prefix of a variable record.
bool well_formed(Bytes b) {
    uint16_t length{};
    return oa::netgame::record_wire_length(b.data(), b.size(), &length, &layout) ==
               oa::netgame::WireError::ok &&
           length == b.size() && length >= oa::netgame::layout_table_length(&layout, b.front());
}

/// Admit both-phase records even outside the loading and playing phases.
bool admitted(int32_t phase, uint8_t type) {
    constexpr uint8_t before = 1, during = 2, both = 3;
    if (phase == loading || phase == joining)
        return shared::narrow_record_admitted(&layout, type, before);
    if (phase == playing)
        return shared::narrow_record_admitted(&layout, type, during);
    return (layout.phase[type] & both) == both;
}
} // namespace

uint32_t net_dispatch_records(Session& s) {
    if (!(s.game.send_enable & OA_KINGDOMS_SEND_ENABLE))
        return 0;
    for (auto& p : players(s))
        p.records_applied = 0;
    auto& h = s.hooks;
    uint32_t count = 0;
    for (;;) {
        SessionNotice notice{};
        const size_t length = need(h.receive, "receive")(h.context, s.packet, s.network, notice);
        if (!length)
            break;
        ++count;
        if (length > s.packet.size()) {
            ++s.malformed;
            continue;
        }
        auto bytes = s.packet.first(length);
        const auto from = static_cast<uint8_t>(index_of(s, s.network.receive_from));
        const auto to = static_cast<uint8_t>(index_of(s, s.network.receive_to));
        auto& sender = s.game.players[from];
        auto& recipient = s.game.players[to];
        if (!s.network.receive_from) {
            if (recipient.occupied && recipient.status == status_local)
                system_message(s, bytes, notice);
            continue;
        }
        if (!well_formed(bytes)) {
            ++s.malformed;
            continue;
        }
        if (!admitted(s.game.match_phase, bytes.front()) || here(sender))
            continue;
        if (!active(sender)) {
            net_send_reject(s, s.network.receive_from, invalid_peer);
            continue;
        }
        if (!active(recipient))
            continue;
        sender.clock_sample = need(h.tick, "tick")(h.context);
        ++sender.records_applied;
        dispatch(s, bytes, from, to);
    }
    need(h.groups, "groups")(h.context);
    need(h.timeout, "timeout")(h.context);
    return count;
}

uint32_t net_player_id(Session& session, uint8_t seat) {
    return shared::seat_id<KingdomsPlayer, SeatAccess>(players(session), seat, seat_rules);
}

uint8_t net_find_player_slot(Session& session, uint32_t id) {
    return static_cast<uint8_t>(index_of(session, id));
}

} // namespace oa::kingdoms::netgame::records
