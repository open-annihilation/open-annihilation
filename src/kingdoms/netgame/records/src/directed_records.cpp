// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/netgame/records.hpp"

#include "oa/kingdoms/sim/core/seats.hpp"
#include "oa/kingdoms/sim/map/areas.hpp"
#include "oa/kingdoms/sim/visibility/sight.hpp"

#include <bit>
#include <cstdio>
#include <utility>

namespace oa::kingdoms::netgame::records {
namespace {

using namespace sim::core::seats;
constexpr int32_t network_mission = 3;

/// Reads the network role in the seat's resolved setup.
uint8_t role(const KingdomsPlayerInfo& info) {
    return std::bit_cast<KingdomsNetPlayerSetup>(info).role;
}

} // namespace

void net_send_directed_byte(
    Session& session,
    const KingdomsPlayer& sender,
    uint8_t target,
    uint8_t value,
    const DirectedHooks& hooks
) {
    const auto& to = session.game.players[target];
    if (!to.occupied || to.status != status_remote ||
        role(session.info[target]) == OA_KINGDOMS_NET_ROLE_NO_LOBBY)
        return;

    if (!hooks.guaranteed)
        not_implemented("net_send_directed_guaranteed");
    const wire::DirectedMessage message{record_type::team, value};
    hooks.guaranteed(hooks.context, sender.directplay_id, to.directplay_id, message);
}

void net_handle_directed_byte(
    Session& session, KingdomsPlayer& receiver, uint8_t sender, uint8_t value
) {
    if (receiver.team_seat[sender] == value)
        return;
    const auto& game = session.game;
    const auto& from = game.players[sender];
    if (!from.occupied || from.status != status_remote)
        return;

    const auto selected = value ? static_cast<oa_ref32>(&receiver - game.players) : sender;
    auto& world = session.world;
    if (!world.units || std::cmp_greater_equal(from.units_end, world.unit_count))
        return;
    for (auto slot = from.units_begin; slot <= from.units_end; ++slot) {
        if (!world.sight)
            not_implemented("team sight maps");
        auto& sight = world.units[slot].sight;
        const auto& hooks = *world.sight;
        sim::visibility::retarget_sight(sight, selected + 1u, game, hooks);
        if (value) {
            const auto& maps = hooks.buffers;
            sim::map::stamp_sight_disk(
                sight,
                receiver,
                maps.los[selected],
                game,
                maps.grid,
                maps.heights,
                1,
                1,
                hooks.area_sight
            );
        }
    }
    receiver.team_seat[sender] = value;
}

void net_send_selected_chat(
    Session& session,
    uint8_t sender,
    std::span<const uint8_t, OA_KINGDOMS_PLAYER_COUNT> selected,
    const char* text,
    uint8_t channel,
    const char* recipient,
    const DirectedHooks& hooks
) {
    const auto& from = session.game.players[sender];
    char line[OA_KINGDOMS_MESSAGE_TEXT_BYTES]{};
    std::snprintf(
        line,
        sizeof line,
        "%.*s%s%s: %s",
        static_cast<int>(sizeof from.name),
        from.name,
        recipient ? "->" : "",
        recipient ? recipient : "",
        text
    );
    for (size_t i = 0; i < selected.size(); ++i) {
        if (!selected[i])
            continue;
        const auto& to = session.game.players[i];
        if (!to.occupied)
            continue;
        if (from.occupied && (session.info[sender].flags_hi & OA_KINGDOMS_INFO_HI_OPEN) &&
            !(session.info[i].flags_hi & OA_KINGDOMS_INFO_HI_OPEN))
            continue;
        if (to.status == status_remote && role(session.info[i]) == OA_KINGDOMS_NET_ROLE_NAMES)
            net_send_chat(session, to, line);
    }
    if (!session.world.mission)
        not_implemented("sim_mission_first_dword");
    if (session.world.mission->kind == network_mission) {
        if (!hooks.report)
            not_implemented("net_submit_chat_report");
        hooks.report(hooks.context, line);
    }
    if (!session.hooks.chat)
        not_implemented("net_handle_chat");
    session.hooks.chat(session.hooks.context, line, channel, 0, session.game.local_seat);
}

} // namespace oa::kingdoms::netgame::records
