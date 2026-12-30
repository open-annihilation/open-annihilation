// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The events the automation endpoint sends unasked to a client that
// subscribed to them: what changed in the screen shown, the battle room and
// the running match. The endpoint learns them by comparing what the game
// holds at each frame's pump stage with what it held at the last, and, while
// a match loads and no frame runs, from the loading's progress; it adds
// nothing to the simulation to learn them and changes nothing of the game.
//
// Each event carries its kind, its number among the client's events (seq),
// and the frame and tick it was seen in, then its own members:
//
//   screen     name, previous (null for the screen shown as the client
//              subscribed to screen), dialogs (those over the screen)
//   player     change ("joined" or "left"), slot, name: a battle-room seat
//   ready      slot, name, ready
//   chat       where ("room" or "match"), from, to (a chat line sent to
//              one player, else absent), text
//   loaded     player and slot (null while this machine's own load has no
//              players yet), progress (0 to 100), local
//   match      change ("started" or "ended"); ended also carries results,
//              winner and tick, taken while the match was still there
//   pause      paused
//   speed      speed (1 to 20; 10 is normal)
//   alliance   from, from_slot, to, to_slot, allied
//   game_over  outcome ("victory" or "defeat"), winner (a name, or null,
//              this machine's own), then results and tick, the same on
//              every machine
//   focus      name (null when no control is focused), label, role. One
//              event when the focused control changes. None when it stays,
//              and none the first time the watch sees the game.
//   transfer   accepted by subscribe, never sent yet: no part of the game
//              that the endpoint reads reports units or resources given
#pragma once

#include "oa/formats/json.hpp"
#include "oa/core/player.h"
#include "oa/app/automation/event_feed.hpp"
#include "reports.hpp"

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace oa {
struct World;
}

namespace oa::ui::frontend_multiplayer {
struct Lobby;
}

namespace oa::app::automation {

/// What the event watch reads of the game at one moment.
struct Observed : ObservedScreen {
    const oa::World* match{}; ///< the running match; null while none runs
    /// The multiplayer screens' lobby while the battle room shows; null
    /// otherwise. Only read.
    oa::ui::frontend_multiplayer::Lobby* room{};
};

/// What the event watch last saw, to which it compares what it sees next.
struct EventWatch : ScreenWatch {
    /// One seat of the battle room.
    struct Seat {
        bool taken{};         ///< a player sits in it
        uint32_t player_id{}; ///< the player's id
        std::string name;     ///< the player's name
        bool ready{};         ///< the player is ready
    };

    bool in_room{};                            ///< the battle room shows
    std::array<Seat, OA_PLAYER_COUNT> seats{}; ///< the battle room's seats
    uint16_t room_chat_next{};                 ///< the room's chat line read next

    const oa::World* match{}; ///< the match being watched; null for none
    bool match_started{};     ///< its start was reported
    bool paused{};            ///< its pause
    uint16_t speed{};         ///< its game speed
    bool decided{};           ///< its outcome was reported
    /// Its results, taken while the world was still there, so the end can
    /// name them after the world has gone.
    std::optional<MatchResults> results;
    uint16_t match_chat_next{}; ///< its message log's line read next
    /// Its players' load progress, 0 to 100.
    std::array<uint8_t, OA_PLAYER_COUNT> load_progress{};
    /// Its players' alliances: alliances[from][to] is nonzero while from allies with to.
    std::array<std::array<uint8_t, OA_PLAYER_COUNT>, OA_PLAYER_COUNT> alliances{};

    /// The progress this machine's loading last reported, 0 to 100; -1 for none.
    int32_t local_load{-1};
};

/// Compares what the game holds now with what the watch saw last, sends
/// an event for each change the hooks want, and keeps what it saw.
///
/// The first time it sees the game it only keeps it; a new battle room
/// and a new match are first seen without seats, ready players, load
/// progress or chat lines, so that those already there are reported as
/// they are found, and with the match's pause, speed and alliances as they
/// are.
///
/// @param[in,out] watch what the watch saw last
/// @param now what the game holds now
/// @param hooks where events go
void watch_events(EventWatch& watch, const Observed& now, const EventHooks& hooks);

/// Notes that the running match is about to go, reporting its end when its
/// start was reported.
///
/// @param[in,out] watch what the watch saw last
/// @param hooks where events go
void watch_match_gone(EventWatch& watch, const EventHooks& hooks);

/// Reports this machine's loading of a match: its mean progress over the
/// loading screen's rows, when it changed.
///
/// @param[in,out] watch what the watch saw last
/// @param match the match being built, whose local player is named; null
///        before it exists
/// @param rows the loading screen's rows, each 0 to 100 percent
/// @param hooks where events go
void watch_loading(
    EventWatch& watch,
    const oa::World* match,
    std::span<const uint8_t> rows,
    const EventHooks& hooks
);

} // namespace oa::app::automation
