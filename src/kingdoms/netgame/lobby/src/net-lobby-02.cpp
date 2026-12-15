// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/netgame/lobby/roster.hpp"

#include "oa/kingdoms/netgame/lobby/battle_room.hpp"
#include "oa/kingdoms/sim/core/phases.hpp"
#include "oa/kingdoms/sim/core/remote.hpp"

#include <cstdio>
#include <cstring>
#include <iterator>
#include <string_view>

namespace oa::kingdoms::netgame::lobby {
namespace {

namespace phases = sim::core::phases;
namespace remote = sim::core::remote;
namespace bank = oa::data::save_bank;

constexpr int32_t no_controller = 0;
constexpr int32_t local_controller = 1;
constexpr int32_t computer_controller = 2;
constexpr uint32_t profile_match = 1;
constexpr uint32_t scenario_match = 2;
constexpr uint8_t seat_ready = 0x20;
constexpr uint8_t no_colour = 0xff;
constexpr uint32_t no_player_id = 0xffffffffu;
constexpr uint32_t reset_all_seats = 1;
constexpr size_t computer_name_bytes = 16;
constexpr size_t account_bytes = 16;

/// Requires every match service reached by the current setup.
template <class Service>
Service required(Service service, std::string_view name) {
    if (!service)
        not_implemented(name);
    return service;
}

/// Finds the setup block by the reference the seat owns.
KingdomsPlayerInfo& info_for(const RosterHooks& hooks, const KingdomsPlayer& seat) {
    auto* info = required(hooks.info_for, "info_for")(hooks.context, seat.player_info);
    if (!info)
        not_implemented("info_for");
    return *info;
}

/// Writes at most fifteen characters, leaving the rest of the name intact.
void set_computer_name(KingdomsPlayer& seat, const char* name) {
    size_t length = 0;
    while (length < computer_name_bytes - 1 && name[length] != '\0')
        ++length;
    std::memmove(seat.name, name, length);
    seat.name[length] = '\0';
}

} // namespace

void net_init_named_seat(
    KingdomsGame& game,
    uint8_t slot,
    int8_t controller,
    int8_t side,
    const char* name,
    const char* profile,
    const RosterHooks& hooks
) {
    if (slot >= std::size(game.players))
        not_implemented("seat index");
    auto& seat = game.players[slot];
    std::memset(seat.sync_flag, 0, sizeof seat.sync_flag);
    std::memset(seat.block_after_sync_flag, 0, sizeof seat.block_after_sync_flag);
    std::memset(seat.apply_block, 0, sizeof seat.apply_block);
    std::memset(seat.block_after_apply_block, 0, sizeof seat.block_after_apply_block);
    std::memset(seat.sync_ack, 0, sizeof seat.sync_ack);
    std::memset(seat.block_after_sync_ack, 0, sizeof seat.block_after_sync_ack);
    std::memset(seat.share_with, 0, sizeof seat.share_with);
    std::memset(seat.team_seat, 0, sizeof seat.team_seat);
    remote::TeamSeatMark parallel{};
    if (slot == OA_KINGDOMS_PLAYER_COUNT) {
        // The spare seat's first mark falls at the start of the second row.
        parallel.mark[0] = remote::team_mark_set;
    } else {
        seat.team_seat[slot] = remote::team_mark_set;
        parallel.mark[slot] = remote::team_mark_set;
    }
    static_assert(sizeof seat.block_after_team_seat == sizeof parallel + 1);
    std::memset(seat.block_after_team_seat, 0, sizeof seat.block_after_team_seat);
    std::memcpy(seat.block_after_team_seat, &parallel, sizeof parallel);

    required(hooks.set_status, "set_status")(hooks.context, seat, controller);
    seat.index = slot;
    phases::sim_reset_seat_alliances(game, remote::alliance_reset_argument, nullptr, {});
    auto& info = info_for(hooks, seat);
    phases::sim_clear_seat_alliance(seat, info);
    seat.squad_group = 0;
    seat.occupied = 1;
    seat.units_live = 1;
    seat.roster_flag = slot;
    if (side >= 0)
        info.side = static_cast<uint8_t>(side);
    static_assert(sizeof info.block_after_unit_modulus_low == sizeof(uint8_t));
    uint8_t options{};
    std::memcpy(&options, info.block_after_unit_modulus_low, sizeof options);
    options &= static_cast<uint8_t>(~seat_ready);
    std::memcpy(info.block_after_unit_modulus_low, &options, sizeof options);
    seat.group = 0;
    seat.directplay_id = slot;
    seat.send_block = 0;

    const auto kind = required(hooks.mission_kind, "sim_mission_first_dword");
    if (kind(hooks.context, game.mission) != profile_match &&
        kind(hooks.context, game.mission) != scenario_match)
        return;
    if (controller == local_controller) {
        if (kind(hooks.context, game.mission) == profile_match) {
            const char* source = profile ? profile : "";
            for (char& ch : seat.name) {
                ch = *source;
                if (ch)
                    ++source;
            }
        } else {
            const char* player =
                required(hooks.lookup, "lookup_sorted_string")(hooks.context, "Player");
            // The localised label is a format with no arguments. A doubled percent
            // prints once. Keep the result within the seat's name.
            size_t length = 0;
            while (*player && length + 1 < sizeof seat.name) {
                if (player[0] == '%' && player[1] == '%')
                    ++player;
                seat.name[length++] = *player++;
            }
            seat.name[length] = '\0';
        }
    } else if (controller == computer_controller) {
        if (kind(hooks.context, game.mission) == scenario_match && game.mission_script)
            return;
        if (!name) {
            if (info.side >= std::size(game.sides))
                not_implemented("side name");
            name = required(hooks.lookup, "lookup_sorted_string")(
                hooks.context, game.sides[info.side].name
            );
        }
        set_computer_name(seat, name);
    }
}

void net_reset_player_roster(KingdomsGame& game, uint8_t joined, const RosterHooks& hooks) {
    for (auto& seat : game.players) {
        const oa_ref32 reference = seat.player_info;
        seat = {};
        seat.player_info = reference;
    }
    game.local_seat = 0;
    game.periodic_seat = 0;
    RosterAssignments assignments;
    std::memcpy(&assignments, game.block_after_input_block, sizeof assignments);
    std::memset(assignments.seats, 0, sizeof assignments.seats);
    std::memcpy(game.block_after_input_block, &assignments, sizeof assignments);

    const auto status = required(hooks.set_status, "set_status");
    for (auto& seat : game.players) {
        seat.index = OA_KINGDOMS_PLAYER_COUNT;
        status(hooks.context, seat, no_controller);
    }
    int number = 0;
    for (auto& seat : game.players) {
        auto& info = info_for(hooks, seat);
        info = {};
        std::snprintf(seat.name, sizeof seat.name, "Player %d", number);
        status(hooks.context, seat, no_controller);
        // Status changes only the controller and role. The other seat fields,
        // including both setup option bits, stay clear from the two resets.
        info.colour = no_colour;
        seat.directplay_id = no_player_id;
        ++number;
    }
    phases::sim_reset_seat_alliances(
        game, reset_all_seats, nullptr, {hooks.context, hooks.info_for}
    );
    if (!joined)
        required(hooks.clear_chat, "clear_chat")(hooks.context, game);
}

void net_load_seat_controllers(KingdomsGame& game, bank::Bank& saved, const RosterHooks& hooks) {
    const auto status = required(hooks.set_status, "set_status");
    for (int i = 0; i < OA_KINGDOMS_PLAYER_COUNT; ++i) {
        auto& seat = game.players[i];
        char account[account_bytes];
        std::snprintf(account, sizeof account, "Player%i", i);
        if (!bank::bank_open_account(&saved, account)) {
            status(hooks.context, seat, no_controller);
            continue;
        }
        status(hooks.context, seat, bank::bank_get_int(&saved, "Controller", no_controller));
        if (required(hooks.mission_kind, "sim_mission_first_dword")(hooks.context, game.mission) ==
                scenario_match &&
            seat.status == computer_controller) {
            const char* side = bank::bank_get_text(&saved, "Side", "AI");
            set_computer_name(seat, bank::bank_get_text(&saved, "Name", side));
        }
    }
}

} // namespace oa::kingdoms::netgame::lobby
