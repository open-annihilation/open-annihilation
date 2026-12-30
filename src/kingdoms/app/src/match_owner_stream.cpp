// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The unit states a player sends for its own units: reading another player's
// stream, reporting and digesting the units, and sending this player's.

#include "match_setup.hpp"

#include "match_walk.hpp"
#include "skirmish.hpp"

#include "oa/base/bytes.hpp"
#include "oa/base/sha256.hpp"
#include "oa/kingdoms/core/combat.h"
#include "oa/kingdoms/core/game.h"
#include "oa/kingdoms/core/net.h"
#include "oa/kingdoms/core/unit.h"
#include "oa/kingdoms/netgame/match_status/reports.hpp"
#include "oa/kingdoms/netgame/match_status/unit_stream.hpp"
#include "oa/kingdoms/netgame/records.hpp"
#include "oa/kingdoms/netgame/records/delivery.hpp"
#include "oa/kingdoms/netgame/records/setup_records.hpp"
#include "oa/kingdoms/netgame/records/unit_records.hpp"
#include "oa/kingdoms/sim/core/remote.hpp"
#include "oa/kingdoms/sim/core/session.hpp"
#include "oa/kingdoms/sim/core/units.hpp"
#include "oa/kingdoms/sim/core/walk.hpp"
#include "oa/kingdoms/sim/movement/carry_links.hpp"
#include "oa/kingdoms/sim/movement/class_motion.hpp"
#include "oa/kingdoms/sim/movement/goals.hpp"
#include "oa/kingdoms/sim/movement/grades.hpp"
#include "oa/kingdoms/sim/movement/path_nav.hpp"
#include "oa/kingdoms/sim/orders/flying_goal.hpp"
#include "oa/kingdoms/sim/orders/issue_orders.hpp"
#include "oa/kingdoms/sim/orders/order_queue.hpp"
#include "oa/kingdoms/sim/orders/placement.hpp"
#include "oa/kingdoms/sim/script/binding.hpp"
#include "oa/netgame/transport/bitstream.hpp"

#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <iterator>
#include <optional>
#include <ostream>
#include <span>
#include <string>

namespace oa::kingdoms::app {

namespace {

namespace remote = sim::core::remote;

/// Keeps single-bit and wider reads at one bounded position, including the
/// final partial word of a record.
remote::BitCursor stream_cursor(oa::netgame::BitReader& reader) {
    return {
        .stream = &reader, .single_bit = [](void* source) -> uint32_t {
            return oa::netgame::bit_reader_read_bit(static_cast<oa::netgame::BitReader*>(source));
        }
    };
}

uint32_t stream_field(void*, remote::BitCursor& cursor, int32_t width) {
    return oa::netgame::bit_reader_read(static_cast<oa::netgame::BitReader*>(cursor.stream), width);
}

remote::MapCoordBits coordinate_bits(const KingdomsGame& game) {
    return {game.map_bits_x, game.map_bits_y};
}

/// Reads an unsigned bit field from a network bit reader.
uint32_t read_stream_bits(void*, void* stream, int32_t width) {
    return oa::netgame::bit_reader_read(
        static_cast<oa::netgame::BitReader*>(stream), static_cast<unsigned>(width)
    );
}

/// Resolves a remote flying navigator in the match's combined path ranges.
sim::movement::RemoteFlyer*
remote_flight_in(const sim::core::units::MotionStore& store, oa_ref32 ref) {
    const auto base = store.paths.size() + store.remote_paths.size() + store.local_flyers.size();
    return ref > base ? &store.remote_flyers[ref - base - 1] : nullptr;
}

/// Consumes a flying unit's movement delta for a slot this machine does not hold.
void read_discarded_flyer(void*, oa::netgame::BitReader& reader) {
    sim::movement::RemoteFlyer scratch{};
    sim::movement::NavigatorHooks nav{};
    nav.read_bits = [](void*, void* stream, int32_t width) {
        return static_cast<int32_t>(read_stream_bits(nullptr, stream, width));
    };
    nav.release_goal_link = [](void*, void*) {};
    nav.read_goal_b = [](void*, void* stream, void*) {
        sim::orders::SeekGoal goal{};
        sim::orders::PlacementHooks place{};
        place.read_bits = read_stream_bits;
        (void)sim::orders::seek_goal_unpack_free(goal, stream, place);
    };
    auto goals = point_links();
    goals.read_bits = read_stream_bits;
    (void)sim::movement::path_read_remote_vtol(scratch, &reader, nav, goals);
}

/// Apply the remote navigator's point and motion fields without disturbing
/// the owning unit or the active goal.
void read_owner_path(void* owner, KingdomsUnit& unit, oa::netgame::BitReader& reader) {
    auto& active = *static_cast<OwnerStream*>(owner);
    auto& store = active.env.motion;
    auto& motion = store.blocks[unit.motion - 1];
    if (auto* flight = remote_flight_in(store, motion.navigator)) {
        namespace orders = sim::orders;
        auto fresh = orders::take_flying_goal(&active.goal_store);

        struct GoalBinding {
            OwnerStream& stream;
            oa_ref32 token{};
        } binding{active, fresh.token};

        auto goal_hooks = point_links();
        goal_hooks.context = &binding;
        goal_hooks.link_rebind = [](void* context,
                                    sim::movement::AirborneLink* link,
                                    KingdomsUnit* subject) {
            auto& bound = *static_cast<GoalBinding*>(context);
            orders::rebind_flying_goal_link(bound.stream.order_queue, bound.token, *link, subject);
        };
        records::FlyerGoalHooks hooks{};
        hooks.context = owner;
        hooks.drop = [](void* context, oa_ref32 goal, uint8_t release) {
            if (!release)
                return;
            auto& state = *static_cast<OwnerStream*>(context);
            state.order_queue.hooks.release_goal(state.order_queue.hooks.context, goal, 1);
            orders::goal_store_release(state.goal_store, goal);
        };
        orders::SeekGoal sliding{};
        const auto links =
            sim::core::walk::motion_links(unit, active.env.defs[unit.def], &motion, active.walk);
        const bool ok = records::net_read_unit_child_bits(
            *flight,
            unit,
            motion,
            *active.env.game,
            links,
            {active.env.units, active.env.map.units_end},
            {fresh.token, &fresh.goal, &sliding},
            reader,
            hooks,
            goal_hooks,
            active.walk.world.motion
        );
        const oa_ref32 unit_ref = active.env.game->unit_array_begin +
                                  static_cast<oa_ref32>(unit.slot_index * sizeof(KingdomsUnit));
        // Navigators carry a slot. Orders and their goals address the packed unit pool.
        if (!flight->prefix.goal) {
            orders::goal_store_release(active.goal_store, fresh.token);
        } else if (sliding.owner.kind == orders::seek_kind) {
            sliding.unit = unit_ref;
            std::memcpy(active.goal_store.slot(fresh.token), &sliding, sizeof sliding);
        } else {
            fresh.goal.unit = unit_ref;
            fresh.goal.owner = {orders::flying_target_kind, 0};
        }
        if (!ok)
            active.load_failure = "network flight goal";
        return;
    }
    auto& route = store.remote_paths[motion.navigator - store.paths.size() - 1];
    remote::RemotePath points{};
    static_assert(std::size(points.points) == sim::movement::path_remote_points);
    for (size_t i = 0; i < std::size(points.points); ++i)
        points.points[i] = {route.points[i].x, route.points[i].z};
    remote::MotionMarks marks{};
    marks.mode = motion.flags;
    marks.mark = static_cast<uint16_t>(motion.rest_heading);
    auto cursor = stream_cursor(reader);
    remote::sim_unpack_motion_bits(
        points, unit, marks, cursor, coordinate_bits(*active.env.game), {owner, stream_field}
    );
    if (oa::netgame::bit_reader_overrun(&reader))
        return;
    for (size_t i = 0; i < std::size(points.points); ++i)
        route.points[i] = {points.points[i].x, points.points[i].z};
    route.count = points.count;
    route.spare = points.extra_present;
    route.copied = points.extra_value;
    motion.flags = marks.mode;
    motion.rest_heading = static_cast<int16_t>(marks.mark);
    motion.due = marks.step_hold;
}

/// The owner clock can run ahead of the local clock. Sample only after
/// the corresponding unit walk or receipt of the complete update.
void report_owner_update(Setup& state, uint8_t seat) {
    if (state.trace_path.empty() || !state.load_failure.empty())
        return;
    if (seat >= OA_KINGDOMS_PLAYER_COUNT ||
        !report_units(state, "NET", *state.report, &state.game.players[seat]))
        state.load_failure = "invalid network unit or controller";
}

/// Apply the sender's rotating full record to the same map and scripts used
/// by local placement.
void read_owner_unit(void* owner, KingdomsUnit& unit, oa::netgame::BitReader& reader) {
    namespace session = sim::core::session;
    auto& active = match(owner);
    auto cursor = stream_cursor(reader);
    session::ApplyHooks apply{};
    apply.context = owner;
    apply.read_bits = stream_field;
    apply.read_signed_bits = [](void*, remote::BitCursor& source, int32_t width) {
        return static_cast<int32_t>(oa::netgame::bit_reader_read_signed(
            static_cast<oa::netgame::BitReader*>(source.stream), width
        ));
    };
    apply.clear_script_word = [](void* context, KingdomsUnit& target) {
        sim::script::model_object(match(context).scripts, target.script_machine).draw_count = 0;
    };
    apply.motion_record = [](void* context, KingdomsUnit& target) {
        return &match(context).motions.at(target.motion - 1);
    };
    apply.reparent = [](void* context, const session::CarryLink* link, uint32_t flag) {
        if (falling_carrier(match(context).slots, link->other))
            return;
        sim::movement::net_handle_carry_link(
            match(context).walk.world.ground.carry, std::bit_cast<KingdomsCarryRecord>(*link), flag
        );
    };
    apply.unit_at = active.pieces.hooks.unit_for_ref;
    apply.activity = active.activity;
    constexpr uint32_t level_bits = 4;
    session::sim_apply_full_unit_state(
        active.env, cursor, unit, level_bits, active.env.map, active.env.footprint, apply
    );
    if (!oa::netgame::bit_reader_overrun(&reader))
        report_owner_update(active, unit.seat_byte);
}

} // namespace

namespace match_calls {

std::optional<std::size_t>
report_units(Setup& state, const char* stage, std::ostream& out, const KingdomsPlayer* owner) {
    std::size_t live = 0;
    std::span<const KingdomsUnit> slots = state.slots;
    if (owner) {
        const auto begin = owner->units_begin;
        const auto end = owner->units_end;
        if (!begin || end < begin || end >= slots.size())
            return std::nullopt;
        slots = slots.subspan(begin, end - begin + 1);
    }
    for (const auto& unit : slots) {
        if (!(unit.flags & OA_KINGDOMS_UNIT_ALIVE))
            continue;
        if (!unit.type_index || unit.type_index >= state.env.def_count)
            return std::nullopt;
        ++live;
        out << stage << " slot " << unit.slot_index << " "
            << state.env.defs[unit.type_index].unitname << " #" << unit.type_index << " XYZ "
            << unit.pos_x << ',' << unit.pos_y << ',' << unit.pos_z << " facing " << unit.heading
            << " health " << unit.health;
        if (owner) {
            const auto& seat = *owner;
            if (unit.seat_byte >= OA_KINGDOMS_PLAYER_COUNT || unit.seat_byte != seat.index)
                return std::nullopt;
            const auto pool = seat.float_object;
            if (!pool || pool > state.pools.size())
                return std::nullopt;
            const auto& info = state.info[unit.seat_byte];
            out << " tick " << state.game.sim_tick << " update " << seat.body_tick << " seat "
                << +seat.index << " id " << seat.directplay_id << " status " << +seat.status
                << " group " << seat.group << " colour " << +info.colour << " mana "
                << state.pools[pool - 1].level << " build " << unit.build_remaining << " dying "
                << bool(unit.flags & OA_KINGDOMS_UNIT_DYING) << " selected "
                << bool(unit.flags & sim::orders::k_order_selected);
        }
        if (state.chapter) {
            out << " seat " << +unit.seat_byte;
            auto link = unit.node_list;
            std::size_t count = 0;
            while (link) {
                const auto* order = state.formations.order(link);
                if (!order || ++count > state.nodes.size())
                    return std::nullopt;
                out << (count == 1 ? " orders " : ",") << state.labels.labels.at(order->kind).name;
                link = order->next;
            }
        }
        out << '\n';
    }
    return live;
}

std::string unit_digest(const Setup& state) {
    constexpr int fraction_bits = 16;
    sha::Hasher hasher;
    std::size_t live = 0;
    for (const auto& unit : state.slots) {
        if (!(unit.flags & OA_KINGDOMS_UNIT_ALIVE) || (unit.flags & OA_KINGDOMS_UNIT_DYING) ||
            unit.seat_byte >= OA_KINGDOMS_PLAYER_COUNT)
            continue;
        ++live;
        const uint32_t words[]{
            state.game.players[unit.seat_byte].directplay_id,
            static_cast<uint32_t>(unit.slot_index),
            static_cast<uint32_t>(unit.type_index),
            static_cast<uint32_t>(unit.pos_x >> fraction_bits),
            static_cast<uint32_t>(unit.pos_y >> fraction_bits),
            static_cast<uint32_t>(unit.pos_z >> fraction_bits),
            static_cast<uint32_t>(static_cast<uint16_t>(unit.heading) >> 8)
        };
        for (const auto word : words) {
            uint8_t bytes[sizeof word];
            oa::base::bytes::store_le32(bytes, word);
            sha::update(hasher, bytes);
        }
    }
    const auto hex = sha::to_hex(sha::finish(hasher));
    constexpr std::size_t shown = 16;
    return "Unit digest " + std::string(hex.data(), shown) + " of " + std::to_string(live) +
           " units at tick " + std::to_string(state.game.sim_tick) + ".";
}

netgame::match_status::UnitStreamHooks owner_stream(Setup& active) {
    active.owner_state.owner = &active;
    active.owner_state.move = [](void* owner, KingdomsUnit& unit) {
        auto& state = match(owner);
        sim::core::walk::step_motion(state.game, unit, *unit_definition(owner, unit), state.walk);
    };
    active.owner_state.settle = [](void* owner, KingdomsUnit& unit) {
        auto& state = match(owner);
        sim::core::walk::settle_unit(state.game, unit, *unit_definition(owner, unit), state.walk);
    };
    active.owner_state.full = read_owner_unit;
    return owner_stream(active.owner_state);
}

void send_owner_state(void* context, KingdomsPlayer& player) {
    auto& walk = *static_cast<MatchWalk*>(context);
    auto& state = match(walk.env.calls.context);
    const auto first = player.units_begin;
    const auto last = player.units_end;
    if (!first || last < first || last >= state.slots.size() || last - first >= max_seat_units ||
        state.rules.unit_modulus <= 0 ||
        static_cast<uint32_t>(state.rules.unit_modulus) > last - first + 1)
        records::not_implemented("owner unit window");
    auto units = std::span(state.slots).subspan(first, last - first + 1);
    std::array<sim::movement::UnitLinks, max_seat_units> links{};
    for (size_t i = 0; i < units.size(); ++i) {
        const auto& unit = units[i];
        if (!(unit.flags & OA_KINGDOMS_UNIT_ALIVE))
            continue;
        const auto* motion = unit.motion ? &state.motions.at(unit.motion - 1) : nullptr;
        links[i] =
            sim::core::walk::motion_links(unit, *unit_definition(&state, unit), motion, state.walk);
    }
    records::UnitStateHooks hooks{};
    hooks.context = &state;
    hooks.veteran_level = [](void* owner, const KingdomsUnit& unit) {
        return match(owner).walk_state.level(unit);
    };
    hooks.changed = [](void* owner, oa_ref32 ref) {
        auto& active = match(owner);
        if (const auto* flight = active.env.motion.local_flyer(ref))
            return static_cast<uint32_t>(flight->flag & 1u);
        const auto& path = ground_path(&active.paths.at(ref - 1));
        const auto& unit = active.slots.at(path.unit);
        return records::net_path_changed(path, active.motions.at(unit.motion - 1));
    };
    hooks.write_delta = [](void* owner, oa_ref32 ref, oa::netgame::BitWriter& writer) {
        auto& active = match(owner);
        if (auto* flight = active.env.motion.local_flyer(ref)) {
            const auto& unit = active.slots.at(flight->prefix.unit);
            records::FlyerGoalHooks goals{};
            goals.context = owner;
            goals.kind = [](void* context, oa_ref32 goal) {
                return match(context).goal_owner(goal).kind;
            };
            const auto token = flight->prefix.goal;
            sim::orders::OrderTarget target{};
            sim::orders::SeekGoal sliding{};
            const KingdomsUnit* followed = nullptr;
            if (token && active.goal_owner(token).kind == sim::orders::seek_kind)
                sliding = active.read_goal<sim::orders::SeekGoal>(token);
            else if (token) {
                target = active.read_goal<sim::orders::OrderTarget>(token);
                if (target.target)
                    followed = active.pieces.hooks.unit_for_ref(owner, target.target);
            }
            records::net_write_unit_child_bits(
                *flight,
                active.motions.at(unit.motion - 1),
                {token, &target, &sliding},
                followed,
                writer,
                goals
            );
            return;
        }
        auto& path = ground_path(&active.paths.at(ref - 1));
        const auto& unit = active.slots.at(path.unit);
        const auto view = formation_view(active, unit);
        records::net_pack_path_state(
            path,
            unit,
            active.motions.at(unit.motion - 1),
            *view.definition,
            view.seat,
            view.slots,
            active.game,
            active.game.map_bits_x,
            active.game.map_bits_y,
            writer
        );
    };
    records::net_send_unit_state(
        state.delivery,
        state.state_cursors,
        player,
        state.rules,
        {units.data(), &units.back()},
        std::span(links).first(units.size()),
        hooks
    );
    report_owner_update(state, player.index);
}

} // namespace match_calls

netgame::match_status::UnitStreamHooks owner_stream(OwnerStream& active) {
    netgame::match_status::UnitStreamHooks hooks{};
    hooks.context = &active;
    hooks.delta = read_owner_path;
    hooks.ground = [](void* owner, oa::netgame::BitReader& reader) {
        sim::movement::RemotePath scratch{};
        netgame::match_status::net_read_discarded_unit_delta(
            scratch, reader, coordinate_bits(*static_cast<OwnerStream*>(owner)->env.game)
        );
    };
    hooks.flyer = read_discarded_flyer;
    hooks.release_flyer = [](void*) {};
    hooks.move = [](void* owner, KingdomsUnit& unit) {
        auto& state = *static_cast<OwnerStream*>(owner);
        state.move(state.owner, unit);
    };
    hooks.settle = [](void* owner, KingdomsUnit& unit) {
        auto& state = *static_cast<OwnerStream*>(owner);
        state.settle(state.owner, unit);
    };
    hooks.full = [](void* owner, KingdomsUnit& unit, oa::netgame::BitReader& reader) {
        auto& state = *static_cast<OwnerStream*>(owner);
        state.full(state.owner, unit, reader);
    };
    return hooks;
}

} // namespace oa::kingdoms::app
