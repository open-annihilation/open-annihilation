// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Ground paths, player setup changes and machine group requests.
#include "oa/kingdoms/netgame/records.hpp"

#include "oa/formats/tdf.hpp"
#include "oa/kingdoms/sim/movement/ground.hpp"
#include "oa/kingdoms/sim/orders/placement.hpp"
#include "oa/kingdoms/sim/orders/squad_slots.hpp"
#include "oa/netgame/match_records/seats.hpp"
#include "oa/netgame/match_records/shaped.hpp"

#include <algorithm>
#include <cstring>

namespace oa::kingdoms::netgame::records {
namespace {
namespace shared = oa::netgame::match_records;
namespace movement = sim::movement;
using Seat = KingdomsPlayer;
using Access = SetupSeatAccess;
constexpr uint8_t seat_count = OA_KINGDOMS_PLAYER_COUNT;
constexpr uint8_t mirrored = 3;
constexpr auto rules = setup_seat_rules;
constexpr int32_t playing = 3;
constexpr uint32_t host_group = 1;
constexpr uint16_t blocked = 4;
constexpr uint8_t setup_type = 0x1e;
using GroupRequest = shared::MachineGroupRequest<0x1f>;

/// Writes a cell number or a full world coordinate, with the choice first.
void write_axis(
    oa::netgame::BitWriter& writer, int16_t point, int16_t footprint, int32_t limit, unsigned bits
) {
    constexpr int half_cell = 8;
    constexpr int cell = 16;
    constexpr unsigned full_bits = 16;
    const auto adjusted = static_cast<int16_t>(point - footprint * half_cell);
    const bool full = adjusted < 0 || adjusted >= limit;
    oa::netgame::bit_writer_write_bit(&writer, full);
    if (full)
        oa::netgame::bit_writer_write(&writer, static_cast<uint16_t>(point), full_bits);
    else
        oa::netgame::bit_writer_write(&writer, static_cast<uint32_t>(adjusted / cell), bits);
}

/// Submits a single record without changing the delivery mode.
void send(Session& s, uint32_t from, uint32_t to, std::span<const uint8_t> bytes) {
    if (!s.hooks.direct)
        not_implemented("net_send_directed");
    s.hooks.direct(s.hooks.context, from, to, bytes, Delivery::normal);
}

/// A host eligible to answer group requests must have a non-free role.
struct HostAccess {
    /// Reads the seat status independently of its occupied word.
    static uint8_t in_use(const Seat& p) { return p.status; }

    /// Reads the entire host mark.
    static uint8_t mark(const KingdomsPlayerInfo& setup) { return setup.host; }
};

} // namespace

uint32_t net_path_changed(const movement::Navigator& nav, const movement::Motion& motion) noexcept {
    return (nav.flags & movement::path_mark_changed) || ((nav.flags ^ motion.flags) & blocked);
}

void net_pack_path_state(
    movement::Navigator& nav,
    const KingdomsUnit& unit,
    const movement::Motion& motion,
    const KingdomsUnitDef& definition,
    const KingdomsPlayer* seat,
    const sim::orders::SquadSlot* squads,
    const KingdomsGame& game,
    unsigned x_bits,
    unsigned z_bits,
    oa::netgame::BitWriter& writer
) {
    constexpr unsigned speed_bits = 32;
    constexpr unsigned count_bits = 2;
    constexpr unsigned heading_bits = 8;
    const int32_t stored = nav.point_count;
    const int32_t count = (nav.flags & movement::path_mark_stored)
                              ? std::min(stored, movement::path_remote_points)
                              : 0;
    const auto slot = static_cast<int32_t>(unit.squad_index);
    oa::netgame::bit_writer_write_bit(&writer, (motion.flags & blocked) != 0);
    const bool held = (nav.flags & movement::path_mark_held) &&
                      sim::orders::sim_slot_occupied(seat, slot, squads);
    oa::netgame::bit_writer_write_bit(&writer, held);
    if (held) {
        const bool water =
            (definition.trait_flags & OA_KINGDOMS_TRAIT_FLOATER) && definition.min_water_depth > 0;
        const auto speed = water ? sim::orders::sim_floater_top_speed(seat, slot, squads)
                                 : sim::orders::sim_ground_top_speed(seat, slot, squads);
        oa::netgame::bit_writer_write(&writer, static_cast<uint32_t>(speed), speed_bits);
    }
    oa::netgame::bit_writer_write(&writer, static_cast<uint32_t>(count), count_bits);
    for (int32_t i = 0; i < count; ++i) {
        movement::PathWaypoint point{};
        // The first two pairs are the anchor and goal at the head of the point list.
        std::memcpy(
            &point,
            reinterpret_cast<const uint8_t*>(&nav) + offsetof(movement::Navigator, anchor_x) +
                i * sizeof point,
            sizeof point
        );
        write_axis(writer, point.x, unit.footprint_x, game.map_pixels_x, x_bits);
        write_axis(writer, point.z, unit.footprint_z, game.map_pixels_y, z_bits);
    }
    const bool stopping = (motion.flags & movement::motion_stop_and_face) != 0;
    oa::netgame::bit_writer_write_bit(&writer, stopping);
    if (stopping)
        oa::netgame::bit_writer_write(
            &writer, static_cast<uint16_t>(motion.rest_heading) >> heading_bits, heading_bits
        );
    nav.flags = static_cast<uint8_t>(
        (nav.flags & ~(blocked | movement::path_mark_changed)) | (motion.flags & blocked)
    );
}

uint32_t net_setup_host_id(const Session& session) {
    const auto setup = session.info.first(seat_count);
    const auto host = std::find_if(setup.begin(), setup.end(), [](const KingdomsPlayerInfo& info) {
        return info.host != 0;
    });
    return shared::seat_id<Seat, Access>(
        {session.game.players, seat_count}, static_cast<size_t>(host - setup.begin()), rules
    );
}

void net_exchange_machine_group(Session& session) {
    auto& game = session.game;
    if (game.match_phase == playing)
        return;
    const std::span<Seat> seats{game.players, seat_count};
    for (auto& p : seats) {
        const bool here = shared::simulated_here<Seat, Access>(p, rules);
        if (!p.occupied || (!here && p.status != mirrored) || p.index == seat_count || p.group)
            continue;
        const auto host = shared::host_seat_index<Seat, HostAccess, HostAccess>(
            seats, UINT8_MAX, [&](const Seat& seat) { return &session.info[&seat - game.players]; }
        );
        if (here && shared::simulated_here<Seat, Access>(game.players[host], rules)) {
            p.group = host_group;
            continue;
        }
        if (host == seat_count)
            continue;
        const auto same = p.status == rules.status_computer
                              ? game.players[game.local_seat].directplay_id
                              : rules.absent_id;
        GroupRequest request{static_cast<uint8_t>(here), p.directplay_id, same};
        constexpr auto length = kingdoms_record_layout().length[GroupRequest::type];
        std::array<uint8_t, length> bytes{};
        const auto error = shared::encode_shaped(
            request,
            GroupRequest::type,
            length,
            bytes.data(),
            bytes.size(),
            nullptr,
            [](auto& visitor, auto& body) { shared::visit_fields(visitor, body); }
        );
        if (error != oa::netgame::WireError::ok)
            not_implemented("machine group request length");
        const auto target = net_setup_host_id(session);
        const auto from = shared::first_machine_player_id<Seat, Access>(seats, rules);
        send(session, from, target, bytes);
    }
}

KingdomsPlayer* net_death_notice_player(KingdomsGame& game, uint32_t id) {
    if (game.players[game.local_seat].send_block == 1)
        return nullptr;
    return shared::seat_of_id<Seat, Access>({game.players, seat_count}, id, rules);
}

void net_send_player_setup(Session& session) {
    auto& game = session.game;
    if (!(game.send_enable & OA_KINGDOMS_SEND_ENABLE))
        return;
    for (size_t i = 0; i < seat_count; ++i) {
        const auto& sender = game.players[i];
        if (!shared::simulated_here<Seat, Access>(sender, rules))
            continue;
        const auto& info = session.info[i];
        const auto checksum =
            oa::formats::tdf::buffer_hash(reinterpret_cast<const uint8_t*>(&info), sizeof info);
        for (size_t j = 0; j < seat_count; ++j) {
            auto& peer = game.players[j];
            if (!peer.occupied || peer.status != mirrored) {
                peer.setup_checksums[i] = 0;
                continue;
            }
            const auto old = peer.setup_checksums[i];
            peer.setup_checksums[i] = checksum;
            if (old != checksum) {
                const wire::PlayerSetup setup{setup_type, info};
                send(
                    session,
                    sender.directplay_id,
                    peer.directplay_id,
                    {reinterpret_cast<const uint8_t*>(&setup), sizeof setup}
                );
            }
        }
    }
    net_exchange_machine_group(session);
}

} // namespace oa::kingdoms::netgame::records
