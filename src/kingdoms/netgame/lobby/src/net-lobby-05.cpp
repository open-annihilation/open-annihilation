// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/netgame/lobby/seats.hpp"

#include "oa/kingdoms/netgame/lobby/battle_room.hpp"
#include "oa/kingdoms/netgame/records/session_records.hpp"
#include "oa/kingdoms/netgame/records/setup_records.hpp"
#include "oa/netgame/match_records/seats.hpp"

#include <cstring>
#include <span>

namespace oa::kingdoms::netgame::lobby {
namespace {

namespace match = oa::netgame::match_records;
constexpr auto rules = records::setup_seat_rules;
constexpr uint8_t remote = 3;
constexpr uint8_t seat_ready = 0x20;
constexpr uint16_t single_player = 1;

/// Unoccupied seats and the spare slot do not reserve machine numbers.
uint32_t active_machine(const KingdomsPlayer& seat) noexcept {
    const bool active = seat.status == remote || seat.status == rules.status_local ||
                        seat.status == rules.status_computer;
    return seat.occupied && active && seat.index != OA_KINGDOMS_PLAYER_COUNT ? seat.group : 0;
}

/// Host eligibility depends on the role, even when the occupied word is clear.
struct HostAccess {
    /// Includes every assigned role.
    static uint8_t in_use(const KingdomsPlayer& seat) { return seat.status; }

    /// Reads the separate host byte of the setup.
    static uint8_t mark(const KingdomsPlayerInfo& info) { return info.host; }
};

/// Requires a match service only when the room uses it.
template <class Service>
Service required(Service service, const char* name) {
    if (!service)
        not_implemented(name);
    return service;
}

} // namespace

void net_drop_live_seats_and_report(records::Session& session, const SeatHooks& hooks) {
    if (!(session.game.send_enable & OA_KINGDOMS_SEND_ENABLE))
        return;

    for (uint8_t i = 0; i < OA_KINGDOMS_PLAYER_COUNT; ++i) {
        const auto& seat = session.game.players[i];
        if (match::simulated_here<KingdomsPlayer, records::SetupSeatAccess>(seat, rules))
            required(session.hooks.drop, "drop")(session.hooks.context, seat.directplay_id);
    }
    required(hooks.release_report, "release_report")(hooks.context);
}

void net_forward_player_colour(
    KingdomsPlayer& seat, int32_t colour, const records::SessionHooks& hooks
) {
    required(hooks.colour, "net_resolve_player_colour")(hooks.context, seat, colour);
}

bool net_report_empty_or_unflagged_seat(const records::Session& session, const SeatHooks& hooks) {
    if (required(hooks.count_remote, "count_remote")(hooks.context) == 0)
        return false;

    bool all_open = true;
    for (uint8_t i = 0; i < OA_KINGDOMS_PLAYER_COUNT; ++i) {
        const auto& seat = session.game.players[i];
        if (!seat.occupied) {
            all_open = false;
            continue;
        }
        const auto& info = session.info[i];
        if (seat.status == rules.status_local || seat.status == rules.status_computer ||
            seat.status == remote) {
            const auto options = info.session_flags;
            if (!(options & seat_ready))
                return false;
        }
        if (!(info.flags_hi & OA_KINGDOMS_INFO_HI_OPEN))
            all_open = false;
    }
    if (session.game.player_count == single_player)
        return false;
    return !all_open;
}

uint8_t net_find_host_seat(const records::Session& session) {
    const auto seats = std::span(session.game.players).first(OA_KINGDOMS_PLAYER_COUNT);
    const auto slot = match::host_seat_index<KingdomsPlayer, HostAccess, HostAccess>(
        seats, UINT8_MAX, [&](const KingdomsPlayer& seat) {
            return &session.info[&seat - seats.data()];
        }
    );
    return static_cast<uint8_t>(slot);
}

uint8_t net_free_machine_group(const KingdomsGame& game) noexcept {
    const auto seats = std::span(game.players).first<OA_KINGDOMS_PLAYER_COUNT>();
    return static_cast<uint8_t>(
        match::free_machine_group(seats, OA_KINGDOMS_PLAYER_COUNT, active_machine)
    );
}

void net_note_shared_machines(KingdomsGame& game) noexcept {
    const auto seats = std::span(game.players).first<OA_KINGDOMS_PLAYER_COUNT>();
    game.shared_machines = match::shared_machine<OA_KINGDOMS_PLAYER_COUNT>(seats, active_machine);
}

bool net_take_host_map(KingdomsPlayerInfo& own, const KingdomsPlayerInfo& host) noexcept {
    if (std::strcmp(own.map_name, host.map_name) == 0)
        return false;
    std::memcpy(own.map_name, host.map_name, sizeof own.map_name);
    own.flags = static_cast<uint8_t>(own.flags | (host.flags & OA_KINGDOMS_INFO_LOW_OPTION));
    return true;
}

void net_store_player_count(KingdomsPlayerInfo& info, uint8_t count) noexcept {
    constexpr uint8_t count_mask = 0x0f;
    info.session_flags = static_cast<uint8_t>((info.session_flags & ~count_mask) | count);
}

uint8_t net_ready_session_flags(uint8_t flags, uint8_t count, bool hosting) noexcept {
    constexpr uint8_t count_mask = 0x0f;
    constexpr uint8_t start_requested = 0x40;
    auto next = static_cast<uint8_t>((flags & ~count_mask) | count | seat_ready);
    if (hosting)
        next = static_cast<uint8_t>(next | start_requested);
    return next;
}

uint8_t net_entering_session_flags(uint8_t flags) noexcept {
    constexpr uint8_t entering = 0x80;
    return static_cast<uint8_t>(flags | entering);
}

void net_toggle_seat_ready(KingdomsPlayerInfo& info) noexcept {
    info.session_flags = static_cast<uint8_t>(info.session_flags ^ seat_ready);
}

} // namespace oa::kingdoms::netgame::lobby
