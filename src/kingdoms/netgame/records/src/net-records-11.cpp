// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/netgame/records/delivery.hpp"
#include "oa/kingdoms/netgame/records.hpp"

#include "oa/base/bytes.hpp"
#include "oa/base/game_math.hpp"
#include "oa/base/rand15.hpp"
#include "oa/kingdoms/sim/orders/placement.hpp"
#include "oa/netgame/match_records/seats.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstring>

namespace oa::kingdoms::netgame::records {
namespace {
namespace match = oa::netgame::match_records;
constexpr match::SeatRules seat_rules{0, 1, 2, 4, UINT32_MAX};

struct SeatAccess {
    static uint32_t id(const KingdomsPlayer& seat) noexcept { return seat.directplay_id; }

    static uint8_t status(const KingdomsPlayer& seat) noexcept { return seat.status; }

    static uint32_t in_use(const KingdomsPlayer& seat) noexcept { return seat.occupied; }
};

/// The host walk skips free statuses. Occupancy matters once a host has been found.
struct HostAccess {
    static uint8_t in_use(const KingdomsPlayer& seat) noexcept { return seat.status; }

    static uint8_t mark(const KingdomsPlayerInfo& info) noexcept { return info.host; }
};

/// The final player record represents a missing host, outside the playable seats.
std::span<const KingdomsPlayer> seats(const KingdomsGame& game) {
    return {game.players, OA_KINGDOMS_PLAYER_COUNT};
}

constexpr uint8_t remote_status = 3;
constexpr uint32_t broadcast_id = 0;
constexpr uint32_t force_send = 1;

/// Resolves the one-based owner reference, independently of the unit's seat byte.
const KingdomsPlayer& unit_owner(const KingdomsGame& game, const KingdomsUnit& unit) {
    if (unit.seat == 0 || unit.seat > OA_KINGDOMS_PLAYER_RECORD_COUNT)
        not_implemented("unit seat");
    return game.players[unit.seat - 1];
}

/// Tests for a seat simulated by this machine.
bool is_local(const KingdomsPlayer& player) {
    return match::simulated_here<KingdomsPlayer, SeatAccess>(player, seat_rules);
}

/// Submits one directed record in the active mode.
uint32_t send_directed(
    RecordSession& session, uint32_t sender, uint32_t target, std::span<const uint8_t> bytes
) {
    if (!session.hooks.directed)
        not_implemented("net_send_directed");
    return session.hooks.directed(session.hooks.context, sender, target, bytes);
}

/// Keeps the last record of a mode in that mode's datagram.
void change_delivery(RecordSession& session, bool guaranteed) {
    if (session.queued) {
        if (!session.hooks.flush)
            not_implemented("flush_channels");
        session.hooks.flush(session.hooks.context, force_send);
    }
    oa::netgame::session::session_set_guaranteed(&session.delivery, guaranteed);
}

/// Restores the previous mode even when the send fails.
template <class Send>
uint32_t with_delivery(RecordSession& session, bool guaranteed, Send send) {
    const bool previous = session.delivery.guaranteed;
    if (previous == guaranteed)
        return send();
    change_delivery(session, guaranteed);
    const auto result = send();
    change_delivery(session, previous);
    return result;
}

/// Releases a one-based slot without changing its owner's stored reference.
template <class T>
void release_slot(std::span<std::unique_ptr<T>> slots, oa_ref32 ref) {
    if (ref > slots.size())
        not_implemented("record storage slot");
    if (ref)
        slots[ref - 1].reset();
}
} // namespace

uint32_t net_send_directed_unguaranteed(
    RecordSession& session, uint32_t sender, uint32_t target, std::span<const uint8_t> bytes
) {
    return with_delivery(session, false, [&] {
        return send_directed(session, sender, target, bytes);
    });
}

uint32_t net_send_directed_guaranteed(
    RecordSession& session, uint32_t sender, uint32_t target, std::span<const uint8_t> bytes
) {
    return with_delivery(session, true, [&] {
        return send_directed(session, sender, target, bytes);
    });
}

uint32_t
net_broadcast_record(RecordSession& session, uint32_t sender, std::span<const uint8_t> bytes) {
    const auto& game = session.game;
    const auto& hooks = session.hooks;
    const auto* from =
        match::seat_of_id<const KingdomsPlayer, SeatAccess>(seats(game), sender, seat_rules);
    if (!from || !is_local(*from) || from->send_block)
        return 0;
    if (!(game.send_enable & OA_KINGDOMS_SEND_ENABLE)) {
        if (hooks.record_local)
            hooks.record_local(hooks.context, from->index, bytes);
        return 1;
    }
    if (session.relay) {
        bool sent[OA_KINGDOMS_PLAYER_COUNT]{};
        for (uint8_t i = 0; i < OA_KINGDOMS_PLAYER_COUNT; ++i) {
            const auto& remote = game.players[i];
            if (remote.occupied && remote.status == remote_status &&
                (remote.group >= OA_KINGDOMS_PLAYER_COUNT || !sent[remote.group])) {
                send_directed(session, sender, remote.directplay_id, bytes);
                if (remote.group < OA_KINGDOMS_PLAYER_COUNT)
                    sent[remote.group] = true;
            }
        }
        return 1;
    }
    if (session.queued) {
        if (!hooks.enqueue)
            not_implemented("net_enqueue_packet_drop_id");
        return hooks.enqueue(hooks.context, sender, bytes);
    }
    if (bytes.empty() || bytes.size() > UINT32_MAX)
        return 0;
    if (!hooks.send)
        not_implemented("session_send");
    const auto size = static_cast<uint32_t>(bytes.size());
    if (hooks.send(&session.delivery, sender, broadcast_id, bytes.data(), size) != 0)
        return 0;
    constexpr auto sent = oa::netgame::TrafficChannel::sent;
    oa::netgame::traffic_stats_count_record(
        &session.traffic, bytes.front(), size, sent, kingdoms_record_layout().last_type
    );
    oa::netgame::traffic_stats_count_datagram(&session.traffic, size, 0, sent);
    return 1;
}

uint32_t
net_broadcast_guaranteed(RecordSession& session, uint32_t sender, std::span<const uint8_t> bytes) {
    return with_delivery(session, true, [&] {
        return net_broadcast_record(session, sender, bytes);
    });
}

uint32_t net_broadcast_unguaranteed(
    RecordSession& session, uint32_t sender, std::span<const uint8_t> bytes
) {
    return with_delivery(session, false, [&] {
        return net_broadcast_record(session, sender, bytes);
    });
}

void net_free_packet_buffer(RecordSession& session, std::span<std::unique_ptr<uint8_t[]>> packets) {
    auto& game = session.game;
    if (game.packet_buffer) {
        release_slot(packets, game.packet_buffer);
        game.packet_buffer = 0;
    }
    if (!session.hooks.close_session)
        not_implemented("close_session");
    session.hooks.close_session(session.hooks.context, game);
}

void net_release_player_buffers(
    const KingdomsPlayer& player,
    std::span<std::unique_ptr<KingdomsPlayerInfo>> setups,
    std::span<std::unique_ptr<uint8_t[]>> sight
) {
    release_slot(setups, player.player_info);
    release_slot(sight, player.los_bytes);
}

uint32_t net_advance_message_ring(KingdomsGame& game, uint32_t delay) {
    constexpr uint32_t ticks_per_second = 30;
    const auto read = game.ring_read;
    if (read == game.ring_write)
        return 0;
    const uint32_t last = game.messages[read].tick + (delay + 1u) * ticks_per_second;
    if (last >= game.sim_tick)
        return 0;
    ++game.ring_read;
    if (game.ring_read == OA_KINGDOMS_MESSAGE_COUNT)
        game.ring_read = 0;
    return 1;
}

void net_broadcast_load_state(RecordSession& session) {
    constexpr uint8_t load_type = 0x26;
    const auto& hooks = session.hooks;
    if (!hooks.progress)
        not_implemented("load_progress");
    const uint8_t progress = hooks.progress(hooks.context);
    if (!hooks.ready)
        not_implemented("mission_ready");
    const LoadRecord record{
        load_type,
        progress,
        static_cast<uint8_t>(hooks.ready(hooks.context, session.game.mission) != 0)
    };
    for (uint8_t i = 0; i < OA_KINGDOMS_PLAYER_COUNT; ++i) {
        auto& player = session.game.players[i];
        if (is_local(player)) {
            player.load_state = progress;
            net_broadcast_record(
                session,
                match::seat_id<KingdomsPlayer, SeatAccess>(seats(session.game), i, seat_rules),
                std::bit_cast<std::array<uint8_t, sizeof record>>(record)
            );
        }
    }
}

void net_send_unit_position(
    RecordSession& session,
    KingdomsUnit& unit,
    int32_t x,
    int32_t y,
    int32_t z,
    const sim::map::MapWorld& world,
    const sim::map::FootprintHooks& hooks
) {
    constexpr uint8_t position_type = 0x29;
    constexpr uint32_t occupied = 1;
    sim::map::sim_move_unit_cell(unit, x, y, z, occupied, world, hooks);
    PositionRecord record{};
    record.type = position_type;
    if (unit.flags & OA_KINGDOMS_UNIT_ALIVE)
        oa::base::bytes::store_le16(record.slot, unit.slot_index);
    oa::base::bytes::store_le32(record.x, static_cast<uint32_t>(x));
    oa::base::bytes::store_le32(record.y, static_cast<uint32_t>(y));
    oa::base::bytes::store_le32(record.z, static_cast<uint32_t>(z));
    const uint32_t sender =
        match::first_machine_player_id<KingdomsPlayer, SeatAccess>(seats(session.game), seat_rules);
    net_broadcast_record(
        session, sender, std::bit_cast<std::array<uint8_t, sizeof record>>(record)
    );
}

void net_send_unit_name(
    RecordSession& session,
    KingdomsUnit& unit,
    std::span<GivenName> names,
    const char* text,
    uint8_t announce
) {
    constexpr uint8_t name_type = 0x0a;
    const auto length = std::min(std::strlen(text) + 1, sizeof(GivenName::text));
    if (!unit.slot_index || unit.slot_index > names.size() || unit.heap_block > names.size())
        not_implemented("given name slot");
    if (unit.heap_block)
        names[unit.heap_block - 1].length = 0;
    unit.heap_block = unit.slot_index;
    auto& name = names[unit.heap_block - 1];
    name.length = static_cast<uint8_t>(length);
    std::memmove(name.text, text, length);
    name.text[length - 1] = 0;
    if (announce) {
        NameRecord record{};
        record.type = name_type;
        oa::base::bytes::store_le16(record.slot, unit.slot_index);
        std::memcpy(record.text, name.text, length);
        const auto& owner = unit_owner(session.game, unit);
        net_broadcast_record(
            session, owner.directplay_id, std::bit_cast<std::array<uint8_t, sizeof record>>(record)
        );
    }
}

namespace {

constexpr uint8_t roster_type = 0x1c;
constexpr uint8_t loaded_type = 0x14;
constexpr uint32_t no_start = 0xff;
constexpr uint32_t automatic_shuffle_count = 3;
constexpr int32_t shuffle_threshold = 16384;

/// Returns the setup referenced by the seat.
const KingdomsPlayerInfo& roster_setup(const KingdomsPlayer& player, const RosterHooks& hooks) {
    if (!hooks.player_info)
        not_implemented("player_info");
    return hooks.player_info(hooks.context, player.player_info);
}

/// Tests whether the seat takes a starting position.
bool takes_start(const KingdomsPlayer& player, const RosterHooks& hooks) {
    return player.occupied && (is_local(player) || player.status == remote_status) &&
           player.index != OA_KINGDOMS_PLAYER_COUNT &&
           !(roster_setup(player, hooks).flags_hi & OA_KINGDOMS_INFO_HI_OPEN);
}

/// Assigns consecutive starts to eligible seats, shuffling the starts before distribution.
void assign_starts(
    const KingdomsGame& game, StartRoster& roster, uint32_t& seed, const RosterHooks& hooks
) {
    const bool shuffle = (roster_setup(game.players[game.local_seat], hooks).flags &
                          OA_KINGDOMS_INFO_RANDOM_START) != 0;
    uint32_t order[OA_KINGDOMS_PLAYER_COUNT]{};
    if (shuffle) {
        uint32_t count = 0;
        for (uint8_t i = 0; i < OA_KINGDOMS_PLAYER_COUNT; ++i) {
            if (takes_start(game.players[i], hooks)) {
                order[count] = count;
                ++count;
            }
        }
        if (count >= automatic_shuffle_count ||
            oa::base::rand15::rand15_step(&seed) >= shuffle_threshold) {
            // Each start trades with a strictly earlier one, never itself.
            for (uint32_t i = 1; i < count; ++i) {
                const auto draw = static_cast<uint32_t>(oa::base::rand15::rand15_step(&seed));
                std::swap(order[i], order[draw % i]);
            }
        }
    }
    uint32_t next = 0;
    for (uint8_t i = 0; i < OA_KINGDOMS_PLAYER_COUNT; ++i) {
        if (takes_start(game.players[i], hooks)) {
            roster.starts[i] = shuffle ? order[next] : next;
            ++next;
        } else {
            roster.starts[i] = no_start;
        }
    }
    roster.assigned = 1;
}

/// Sends one snapshot to the remote seats still waiting and acknowledges local seats in place.
void send_roster(RecordSession& session, const StartRoster& roster) {
    auto& game = session.game;
    RosterRecord record{};
    record.type = roster_type;
    for (uint8_t i = 0; i < OA_KINGDOMS_PLAYER_COUNT; ++i) {
        oa::base::bytes::store_le32(
            record.entries[i].id,
            match::seat_id<KingdomsPlayer, SeatAccess>(seats(session.game), i, seat_rules)
        );
        record.entries[i].start = static_cast<uint8_t>(roster.starts[i]);
    }
    for (uint8_t i = 0; i < OA_KINGDOMS_PLAYER_COUNT; ++i) {
        auto& player = game.players[i];
        if (game.roster_ack[i] || !player.occupied)
            continue;
        if (player.status == remote_status) {
            player.roster_flag = record.entries[i].start;
            const auto destination = oa::base::bytes::load_le32(record.entries[i].id);
            send_directed(
                session,
                match::first_id_with_status<KingdomsPlayer, SeatAccess>(
                    seats(game), seat_rules.status_local, seat_rules
                ),
                destination,
                {reinterpret_cast<const uint8_t*>(&record), sizeof record}
            );
        } else if (is_local(player)) {
            player.roster_flag = record.entries[i].start;
            game.roster_ack[i] = 1;
        }
    }
}

} // namespace

uint32_t net_send_loaded_and_roster(
    RecordSession& session, StartRoster& roster, uint32_t& seed, const RosterHooks& hooks
) {
    const auto& game = session.game;
    const auto host_index = match::host_seat_index<KingdomsPlayer, HostAccess, HostAccess>(
        seats(game), UINT8_MAX, [&](const KingdomsPlayer& seat) {
            return &roster_setup(seat, hooks);
        }
    );
    const bool host = is_local(game.players[host_index]);
    if (host) {
        for (uint8_t i = 0; i < OA_KINGDOMS_PLAYER_COUNT; ++i) {
            const auto& player = game.players[i];
            if (player.occupied && player.status == remote_status &&
                !(player.load_flag & OA_KINGDOMS_LOAD_MARK))
                return 0;
        }
        if (!roster.assigned)
            assign_starts(game, roster, seed, hooks);
    }

    bool complete = true;
    for (uint8_t i = 0; i < OA_KINGDOMS_PLAYER_COUNT; ++i) {
        const auto& player = game.players[i];
        if (player.occupied && player.status == remote_status &&
            (!game.loaded_ack[i] || (host && !game.roster_ack[i]))) {
            complete = false;
            break;
        }
    }
    if (host)
        send_roster(session, roster);

    if (!host || complete) {
        const uint8_t loaded[] = {loaded_type};
        for (uint8_t i = 0; i < OA_KINGDOMS_PLAYER_COUNT; ++i) {
            if (is_local(game.players[i]))
                net_broadcast_record(
                    session,
                    match::seat_id<KingdomsPlayer, SeatAccess>(seats(session.game), i, seat_rules),
                    loaded
                );
        }
    }
    return complete ? 1u : 0u;
}

namespace {
constexpr uint32_t flyer_target_kind = 2;
constexpr uint32_t flyer_slide_kind = 3;
constexpr uint32_t flyer_empty_tag = 0;
constexpr uint32_t flyer_target_tag = 1;
constexpr uint32_t flyer_slide_tag = 2;
constexpr unsigned flyer_field_bits = 2;
constexpr uint16_t flyer_motion_mask = 3;
constexpr uint8_t flyer_keep_flags = 0xf8;
constexpr uint8_t flyer_release_slot = 1;
} // namespace

void net_write_unit_child_bits(
    sim::movement::LocalFlyer& flyer,
    const sim::movement::Motion& motion,
    const FlyerGoalSlot& goal,
    const KingdomsUnit* followed,
    oa::netgame::BitWriter& writer,
    const FlyerGoalHooks& hooks
) {
    if (flyer.prefix.goal == 0) {
        oa::netgame::bit_writer_write(&writer, flyer_empty_tag, flyer_field_bits);
    } else {
        if (!hooks.kind)
            not_implemented("flyer_goal_kind");
        if (hooks.kind(hooks.context, flyer.prefix.goal) == flyer_target_kind) {
            oa::netgame::bit_writer_write(&writer, flyer_target_tag, flyer_field_bits);
            if (!goal.target)
                not_implemented("flyer_target");
            sim::movement::GoalHooks stream{};
            stream.write_bits = [](void*, void* out, int32_t value, int32_t width) {
                oa::netgame::bit_writer_write(
                    static_cast<oa::netgame::BitWriter*>(out),
                    static_cast<uint32_t>(value),
                    static_cast<unsigned>(width)
                );
            };
            sim::movement::path_write_vtol_goal(*goal.target, followed, &writer, stream);
        } else if (hooks.kind(hooks.context, flyer.prefix.goal) == flyer_slide_kind) {
            oa::netgame::bit_writer_write(&writer, flyer_slide_tag, flyer_field_bits);
            if (!goal.sliding)
                not_implemented("sliding goal");
            sim::orders::PlacementHooks stream{};
            stream.write_bits = [](void*, void* out, uint32_t value, int32_t width) {
                oa::netgame::bit_writer_write(
                    static_cast<oa::netgame::BitWriter*>(out), value, static_cast<unsigned>(width)
                );
            };
            sim::orders::seek_goal_pack(*goal.sliding, &writer, stream);
        }
    }
    const uint32_t mode = motion.flags & flyer_motion_mask;
    oa::netgame::bit_writer_write(&writer, mode, flyer_field_bits);
    flyer.flag = static_cast<uint8_t>((flyer.flag & flyer_keep_flags) | (mode << 1));
}

bool net_read_unit_child_bits(
    sim::movement::RemoteFlyer& flyer,
    KingdomsUnit& unit,
    sim::movement::Motion& motion,
    const KingdomsGame& game,
    const sim::movement::UnitLinks& links,
    sim::map::UnitWindow units,
    FlyerGoalSlot goal,
    oa::netgame::BitReader& reader,
    const FlyerGoalHooks& hooks,
    const sim::movement::GoalHooks& targets,
    const sim::movement::ClassMotionHooks& activity
) {
    if (flyer.prefix.goal != 0) {
        if (!hooks.drop)
            not_implemented("drop_flyer_goal");
        hooks.drop(hooks.context, flyer.prefix.goal, flyer_release_slot);
        flyer.prefix.goal = 0;
    }
    const uint32_t tag = oa::netgame::bit_reader_read(&reader, flyer_field_bits);
    if (oa::netgame::bit_reader_overrun(&reader))
        return false;
    if (tag == flyer_target_tag && goal.target) {
        auto stream = targets;
        stream.read_bits = [](void*, void* in, int32_t width) {
            return oa::netgame::bit_reader_read(
                static_cast<oa::netgame::BitReader*>(in), static_cast<unsigned>(width)
            );
        };
        (void)sim::movement::path_read_vtol_goal(
            *goal.target, flyer.prefix.unit, &reader, units, stream
        );
        flyer.prefix.goal = goal.slot;
    } else if (tag == flyer_slide_tag && goal.sliding) {
        sim::orders::PlacementHooks stream{};
        stream.read_bits = [](void*, void* in, int32_t width) {
            return oa::netgame::bit_reader_read(
                static_cast<oa::netgame::BitReader*>(in), static_cast<unsigned>(width)
            );
        };
        sim::orders::seek_goal_unpack(*goal.sliding, flyer.prefix.unit, &reader, stream);
        flyer.prefix.goal = goal.slot;
    }
    const auto mode = oa::netgame::bit_reader_read(&reader, flyer_field_bits);
    if (oa::netgame::bit_reader_overrun(&reader))
        return false;
    sim::movement::sim_set_motion_mode(
        motion, unit, game, links, static_cast<int32_t>(mode), activity
    );
    return true;
}

uint16_t net_send_unit_convert(
    RecordSession& session,
    sim::combat::Announcements& combat,
    const ConvertHooks& hooks,
    KingdomsUnit& unit,
    const KingdomsPlayer& target,
    const UnitConvertRecord* incoming
) {
    constexpr uint32_t build_delay = 150;
    constexpr uint8_t conversion_type = 0x13;
    constexpr int32_t removal_damage = 30000;
    constexpr uint32_t conversion_hit = 6;
    constexpr int standing_shift = 16;
    if ((unit.seat && &unit_owner(session.game, unit) == &target) ||
        (unit.flags & OA_KINGDOMS_UNIT_ALIVE) == 0 || (unit.flags & sim::orders::k_order_held) != 0)
        return 0;

    if (hooks.mission_convert == nullptr)
        not_implemented("mission_convert");
    hooks.mission_convert(hooks.context, session.game.mission_end, unit);
    const auto& owner = unit_owner(session.game, unit);
    if (target.occupied == 0)
        return 0;
    if (is_local(owner) && target.status == remote_status) {
        unit.occupy_follow = build_delay;
        unit.flags &= ~sim::orders::k_order_selected;
        UnitConvertRecord out{};
        out.type = conversion_type;
        oa::base::bytes::store_le32(
            out.new_owner, match::seat_id<KingdomsPlayer, SeatAccess>({&target, 1}, 0, seat_rules)
        );
        oa::base::bytes::store_le16(out.slot, unit.slot_index);
        const int32_t remaining = oa::base::game_math::truncate_low32(unit.build_remaining);
        oa::base::bytes::store_le32(out.build, static_cast<uint32_t>(remaining));
        oa::base::bytes::store_le32(out.health, static_cast<uint32_t>(unit.health));
        oa::base::bytes::store_le16(out.bank, unit.bank);
        oa::base::bytes::store_le16(out.heading, unit.heading);
        oa::base::bytes::store_le16(out.pitch, unit.pitch);
        (void)net_broadcast_record(
            session, owner.directplay_id, std::bit_cast<std::array<uint8_t, sizeof out>>(out)
        );
        if (!hooks.hit)
            not_implemented("net_send_weapon_hit");
        hooks.hit(combat, nullptr, unit, removal_damage, conversion_hit, 0);
        return 0;
    }

    if (!is_local(target))
        return 0;
    auto& env = combat.units;
    if (!hooks.place)
        not_implemented("sim_place_unit");
    KingdomsUnit* placed = hooks.place(
        env,
        target.index,
        unit.type_index,
        unit.pos_x,
        unit.pos_y,
        unit.pos_z,
        1,
        unit.flags & sim::orders::k_order_occupancy,
        0,
        0,
        0
    );
    if (placed == nullptr)
        return 0;
    if (env.defs == nullptr || placed->def >= static_cast<uint32_t>(env.def_count))
        not_implemented("unit definition");
    const uint32_t traits = env.defs[placed->def].trait_flags;
    placed->flags = (placed->flags & ~OA_KINGDOMS_UNIT_MOVE_ORDER) |
                    ((traits & OA_KINGDOMS_TRAIT_STANDING_MOVE) << standing_shift);
    placed->flags = (placed->flags & ~OA_KINGDOMS_UNIT_FIRE_ORDER) |
                    ((traits & OA_KINGDOMS_TRAIT_STANDING_FIRE) << standing_shift);
    placed->flags = (placed->flags & ~OA_KINGDOMS_UNIT_UNIT_ORDER) |
                    ((traits & OA_KINGDOMS_TRAIT_STANDING_ORDER) << standing_shift);
    placed->speed_limit = unit.speed_limit;
    if (incoming != nullptr) {
        placed->health = static_cast<int16_t>(oa::base::bytes::load_le16(incoming->health));
        const int32_t remaining = static_cast<int32_t>(oa::base::bytes::load_le32(incoming->build));
        placed->build_remaining = static_cast<float>(remaining);
        placed->bank = oa::base::bytes::load_le16(incoming->bank);
        placed->heading = oa::base::bytes::load_le16(incoming->heading);
        placed->pitch = oa::base::bytes::load_le16(incoming->pitch);
    } else {
        placed->health = unit.health;
        placed->build_remaining = unit.build_remaining;
        placed->bank = unit.bank;
        placed->heading = unit.heading;
        placed->pitch = unit.pitch;
        if (!hooks.hit)
            not_implemented("net_send_weapon_hit");
        hooks.hit(combat, nullptr, unit, removal_damage, conversion_hit, 0);
    }
    if (!hooks.activity || env.activity == nullptr)
        not_implemented("net_send_unit_activity");
    hooks.activity(*placed, unit.activity, 1, *env.activity);
    hooks.activity(*placed, static_cast<uint8_t>(~unit.activity), 0, *env.activity);
    return placed->slot_index;
}

} // namespace oa::kingdoms::netgame::records
