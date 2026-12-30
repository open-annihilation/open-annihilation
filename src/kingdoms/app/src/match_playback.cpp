// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Playing a recorded match: its orders and packets, tick by tick.

#include "match_setup.hpp"
#include "recording_keyframes.hpp"

#include "oa/kingdoms/core/game.h"
#include "oa/kingdoms/core/net.h"
#include "oa/kingdoms/core/unit.h"
#include "oa/kingdoms/netgame/match_status/unit_stream.hpp"
#include "oa/kingdoms/netgame/records/record_types.hpp"
#include "oa/kingdoms/netgame/records/session_records.hpp"
#include "oa/kingdoms/netgame/records/status_records.hpp"
#include "oa/kingdoms/netgame/records/transfer_records.hpp"
#include "oa/kingdoms/sim/combat/announcements.hpp"
#include "oa/kingdoms/sim/core/units.hpp"
#include "oa/netgame/transport/session.hpp"
#include "oa/netgame/transport/wire.hpp"

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <optional>
#include <span>
#include <utility>

namespace oa::kingdoms::app {

namespace {

/// Tests whether a recorded record names units the battle can hold. A hit must
/// name a slot of a seated player, and a placement a free slot of its sender's.
bool playable_record(const Setup& state, std::span<const uint8_t> bytes, uint32_t from) {
    const auto holds = [](const KingdomsPlayer& seat, uint32_t slot) {
        return seat.occupied && slot >= seat.units_begin && slot <= seat.units_end;
    };
    if (bytes.front() == records::record_type::hit) {
        sim::combat::HitRecord record{};
        std::memcpy(&record, bytes.data(), std::min(bytes.size(), sizeof record));
        return std::ranges::any_of(state.game.players, [&](const KingdomsPlayer& seat) {
            return holds(seat, record.target);
        });
    }
    if (bytes.front() != records::record_type::spawn)
        return true;
    units::UnitSpawnMessage spawn{};
    std::memcpy(&spawn, bytes.data(), std::min(bytes.size(), sizeof spawn));
    return spawn.type && spawn.type < state.env.def_count &&
           std::ranges::any_of(
               state.game.players,
               [&](const KingdomsPlayer& seat) {
                   return seat.directplay_id == from && holds(seat, spawn.slot);
               }
           ) &&
           !(state.slots.at(spawn.slot).flags & OA_KINGDOMS_UNIT_ALIVE);
}

/// Applies the records due by this tick, then holds the battle once the last
/// one has been played.
void play_recorded_tick(void* owner) {
    auto& active = match(owner);
    auto& playback = *active.recorded;
    if (!active.load_failure.empty())
        return;
    const bool ended = playback.ended();
    records::net_dispatch_records(active.session);
    if (active.session.malformed && active.load_failure.empty())
        active.load_failure = "a recorded game record";
    // The player's machine had stopped sending, so no record ends their units.
    for (int seat; (seat = playback.next_departure(active.game.sim_tick)) >= 0;)
        sim::combat::sim_destroy_player_units(active.announcements, static_cast<uint8_t>(seat + 1));
    playback.release_ended_players(active.game);
    if (ended || !playback.ended())
        return;
    leader_board_hooks(active).announce(owner, "The recording has ended.");
    active.game.pause_bit |= OA_KINGDOMS_PAUSE_BIT;
    *active.report << "Recording ended at tick " << active.game.sim_tick << ", " << playback.taken()
                   << " records played.\n";
    for (const auto& seat : active.game.players)
        if (seat.occupied && seat.index != active.game.local_seat)
            *active.report << "Recorded player " << seat.name << " ended with " << seat.kills
                           << " kills, " << seat.losses << " losses, score " << seat.score << ".\n";
    *active.report << unit_digest(active) << '\n';
    // A run counted in ticks lists its units once it has stopped.
    if (active.presenting && !report_units(active, "WATCH", *active.report))
        active.load_failure = "a recorded unit";
}

/// Plays on at the speed a recorded player set.
///
/// @param[in,out] active the match
/// @param speed the speed
void follow_recorded_speed(Setup& active, uint8_t speed) {
    records::net_send_speed(active.delivery, active.speed, speed, false, speed_hooks(active));
    *active.report << "Game speed " << active.speed.target << " at tick " << active.game.sim_tick
                   << ".\n";
}

} // namespace

namespace match_calls {

void run_recording_ahead(LiveBattle& battle, bool whole) {
    using std::chrono::steady_clock;
    constexpr std::size_t ticks_a_step = 30;
    // A window shows and answers between turns this long.
    constexpr auto turn = std::chrono::milliseconds(100);
    auto& state = *battle.state;
    auto& game = state.game;
    // The ticks go by as fast as they can: a recorded speed waits until they have.
    const bool followed = std::exchange(state.display_clock, false);
    const auto began = steady_clock::now();
    bool moves = true;
    if (state.recording_keyframes)
        state.recording_keyframes->landing = *battle.run_ahead_to;
    while (moves && game.sim_tick < *battle.run_ahead_to) {
        const std::size_t left = *battle.run_ahead_to - game.sim_tick;
        moves =
            advance_match(state, std::min(left, ticks_a_step), tick::ReplayOutput::simulation) != 0;
        if (!whole && steady_clock::now() - began >= turn)
            break;
    }
    if (state.recording_keyframes)
        state.recording_keyframes->landing = 0;
    state.display_clock = followed;
    // A recording that has ended goes no further.
    if (moves && game.sim_tick < *battle.run_ahead_to)
        return;
    battle.run_ahead_to.reset();
    if (const auto speed = std::exchange(state.recorded_speed, {}); speed && followed)
        follow_recorded_speed(state, *speed);
}

void fill_battle_issue_tables(Setup& active) {
    auto& view = active.battle;
    auto& env = active.env;
    view.tables.units = env.units;
    view.tables.unit_count = static_cast<uint32_t>(env.unit_count);
    view.tables.definitions = env.defs;
    view.tables.definition_count = static_cast<uint32_t>(env.def_count);
    view.tables.hot_ids = active.hot.data();
    view.tables.hot_capacity = static_cast<uint32_t>(active.hot.size());
    view.tables.plots = active.radar.data();
    view.tables.plot_capacity = static_cast<uint32_t>(active.radar.size());
}

void bind_playback(Setup& setup) {
    auto& hooks = setup.hooks;
    hooks.send_ping = [](void*) {};
    hooks.sync_object = [](void*, int32_t) {};
    hooks.dispatch_records = play_recorded_tick;
    setup.game.send_enable |= OA_KINGDOMS_SEND_ENABLE;
    setup.delivery.hooks.send =
        [](oa::netgame::session::Session*, uint32_t, uint32_t, const uint8_t*, uint32_t) noexcept {
            return uint32_t{};
        };
    setup.delivery.hooks.directed = [](void*, uint32_t, uint32_t, std::span<const uint8_t>) {
        return uint32_t{};
    };
    constexpr std::size_t reply_bytes = 256;
    setup.recorded_packet.resize(std::max(setup.recorded->watch().largest, reply_bytes));
    setup.session.packet = setup.recorded_packet;
    auto& events = setup.session.hooks;
    events.receive = [](void* owner,
                        std::span<uint8_t> packet,
                        KingdomsNetSession& network,
                        records::SessionNotice&) -> size_t {
        auto& active = match(owner);
        if (!active.load_failure.empty())
            return 0;
        const auto& watcher = active.game.players[active.game.local_seat];
        const auto size =
            active.recorded->receive(active.game.sim_tick, packet, network, watcher.directplay_id);
        if (size && !playable_record(active, packet.first(size), network.receive_from)) {
            active.load_failure = "a recorded game record";
            return {};
        }
        return size;
    };
    events.tick = [](void* owner) { return match(owner).game.sim_tick; };
    events.groups = [](void*) {};
    events.timeout = [](void*) {};
    // The recorded speed changes how fast a player sees the ticks pass. A run
    // that steps by frames or ticks has no such clock and stays at normal speed.
    events.speed = [](void* owner, uint8_t speed, int32_t) {
        auto& active = match(owner);
        if (active.display_clock)
            follow_recorded_speed(active, speed);
        else
            active.recorded_speed = speed;
    };
    events.state = [](void* owner, KingdomsPlayer& sender, std::span<const uint8_t> bytes) {
        auto& active = match(owner);
        if (active.load_failure.empty() &&
            netgame::match_status::net_apply_unit_state(
                active.env, &sender, bytes, active.rules, owner_stream(active)
            ) != oa::netgame::WireError::ok)
            active.load_failure = "a recorded unit state";
    };
    events.placement = [](void* owner, std::span<const uint8_t> bytes, KingdomsPlayer& sender) {
        auto& active = match(owner);
        records::wire::PlayerStatus message{};
        std::memcpy(&message, bytes.data(), sizeof message);
        // The players answered each other when the game was played. An answer
        // from the watcher would hold the sender's score at its present value.
        message.request = 0;
        records::StatusSession status{
            active.delivery, std::span(active.info).first<OA_KINGDOMS_PLAYER_COUNT>()
        };
        const auto seats = victory_seats(active);
        records::net_handle_player_status(
            status, message, &sender, {current_victory(active), active.selected.header, seats, {}}
        );
    };
}

} // namespace match_calls

} // namespace oa::kingdoms::app
