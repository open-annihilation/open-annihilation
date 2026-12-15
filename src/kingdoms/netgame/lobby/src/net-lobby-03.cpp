// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/netgame/lobby/selection.hpp"

#include "oa/base/text.hpp"
#include "oa/kingdoms/netgame/lobby/battle_room.hpp"
#include "oa/kingdoms/netgame/records/session_records.hpp"
#include "oa/kingdoms/netgame/records/setup_records.hpp"
#include "oa/kingdoms/ui/frontend/lobby.hpp"
#include "oa/kingdoms/ui/frontend/screens.hpp"

namespace oa::kingdoms::netgame::lobby {
namespace {

constexpr int32_t confirmed = 1;
constexpr uint8_t rejected = 1;
constexpr uint8_t free_status = 0;
constexpr uint32_t no_player = 0xffffffffu;
constexpr int32_t roster_changed = 4;
constexpr uint8_t both_lists = 3;
constexpr int32_t no_selection = -1;

/// Requires each screen and session service when the dialog reaches it.
template <class Service>
Service required(Service service, const char* name) {
    if (!service)
        not_implemented(name);
    return service;
}

} // namespace

void net_copy_search_address(ui::frontend::SelectGame& dialog, const char* address) {
    base::text::copy_terminated(dialog.search_address, address);
}

void net_reject_selected_seat(
    records::Session& session,
    int32_t& selected,
    int32_t answer,
    const ui::frontend::screens::ScreenHooks& screen
) {
    const auto lock = required(screen.text_lock, "text_get_lock_singleton");
    required(screen.text_acquire, "text_acquire_thread_lock")(screen.context, lock(screen.context));
    if (answer == confirmed) {
        auto& players = session.game.players;
        records::net_send_reject(session, players[selected].directplay_id, rejected);
        auto& seat = players[selected];
        base::text::copy_terminated(seat.name, "Empty");
        const auto& hooks = session.hooks;
        required(hooks.set_status, "set_status")(hooks.context, seat, free_status);
        auto& cleared = players[selected];
        cleared.occupied = 0;
        cleared.directplay_id = no_player;
        cleared.group = 0;
        required(hooks.refresh, "refresh")(hooks.context);
        records::net_send_player_setup(session);
        required(hooks.update, "update")(hooks.context, roster_changed, both_lists);
    }
    selected = no_selection;
    required(screen.text_release, "text_release_thread_lock")(screen.context, lock(screen.context));
}

} // namespace oa::kingdoms::netgame::lobby
