// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The events the automation endpoint sends (events.hpp).
#include "events.hpp"

#include "reports.hpp"

#include "oa/core/game_state.h"
#include "oa/core/world.h"
#include "oa/sim/messages.hpp"
#include "oa/ui/frontend_multiplayer/lobby.hpp"

#include <algorithm>
#include <optional>
#include <string>
#include <utility>

namespace oa::app::automation {
namespace {

namespace mp = oa::ui::frontend_multiplayer;

// The name the endpoint gives the screen a match is played on.
constexpr std::string_view kMatchScreen = "match";
// Game.sim_run_flags: the match is paused.
constexpr uint16_t kRunFlagPaused = 0x0001;
// The most a loading screen's row reports, in percent.
constexpr uint32_t kFullProgress = 100;
// What starts and ends a chat line's sender ("<Name> text"), and what
// separates the sender from the one player a line goes to ("<Name->To> text").
constexpr std::string_view kSenderOpen = "<";
constexpr std::string_view kSenderClose = "> ";
constexpr std::string_view kSenderTo = "->";

/// Sends a chat event for a line of a chat ring, when the line is a chat
/// line ("<Name> text" or "<Name->To> text").
///
/// @param hooks where events go
/// @param where "room" or "match"
/// @param line the line, in the game's code page (game_text)
void send_chat(const EventHooks& hooks, std::string_view where, std::string_view line) {
    if (!line.starts_with(kSenderOpen))
        return;
    const size_t close = line.find(kSenderClose);
    if (close == std::string_view::npos)
        return;
    std::string_view from = line.substr(kSenderOpen.size(), close - kSenderOpen.size());
    std::string_view to;
    if (const size_t arrow = from.find(kSenderTo); arrow != std::string_view::npos) {
        to = from.substr(arrow + kSenderTo.size());
        from = from.substr(0, arrow);
    }
    auto event = begin_wanted_event(hooks, event_kind::chat);
    if (!event)
        return;
    event->key("where");
    event->string(where);
    event->key("from");
    event->string(from);
    if (!to.empty()) {
        event->key("to");
        event->string(to);
    }
    event->key("text");
    event->string(line.substr(close + kSenderClose.size()));
    hooks.send(hooks.context, *event);
}

/// Sends a player event: a seat of the battle room taken or left.
///
/// @param hooks where events go
/// @param change "joined" or "left"
/// @param slot the seat
/// @param name the player's name
void send_seat(
    const EventHooks& hooks, std::string_view change, uint8_t slot, std::string_view name
) {
    auto event = begin_wanted_event(hooks, event_kind::player);
    if (!event)
        return;
    event->key("change");
    event->string(change);
    event->key("slot");
    event->integer(slot);
    event->key("name");
    event->string(name);
    hooks.send(hooks.context, *event);
}

/// Compares the battle room with what the watch saw of it last.
///
/// @param[in,out] watch what the watch saw last
/// @param lobby the lobby, while the battle room shows; null otherwise
/// @param hooks where events go
void watch_room(EventWatch& watch, mp::Lobby* lobby, const EventHooks& hooks) {
    if (lobby == nullptr || lobby->game == nullptr) {
        watch.in_room = false;
        watch.seats = {};
        return;
    }
    oa::Game& game = *lobby->game;
    if (!watch.in_room) {
        watch.in_room = true;
        watch.seats = {};
        watch.room_chat_next = static_cast<uint16_t>(mp::lobby_chat_tail(game) % mp::kChatLines);
    }
    for (uint8_t slot = 0; slot < OA_PLAYER_COUNT; ++slot) {
        oa::Player& player = mp::slot_player(*lobby, slot);
        const bool taken = mp::slot_active(player);
        EventWatch::Seat& seat = watch.seats[slot];
        if (seat.taken && (!taken || seat.player_id != player.player_id)) {
            send_seat(hooks, "left", slot, seat.name);
            seat = {};
        }
        if (!taken)
            continue;
        const std::string name = game_text(player.name, sizeof player.name);
        if (!seat.taken) {
            seat.taken = true;
            seat.player_id = player.player_id;
            send_seat(hooks, "joined", slot, name);
        }
        seat.name = name;
        const mp::PlayerSetupInfo* info = mp::slot_info(*lobby, slot);
        const bool ready = info != nullptr && (info->options & mp::option::ready) != 0;
        if (ready != seat.ready) {
            seat.ready = ready;
            if (auto event = begin_wanted_event(hooks, event_kind::ready)) {
                event->key("slot");
                event->integer(slot);
                event->key("name");
                event->string(name);
                event->key("ready");
                event->boolean(ready);
                hooks.send(hooks.context, *event);
            }
        }
    }
    const auto head = static_cast<uint16_t>(mp::lobby_chat_head(game) % mp::kChatLines);
    for (; watch.room_chat_next != head;
         watch.room_chat_next = static_cast<uint16_t>((watch.room_chat_next + 1) % mp::kChatLines))
        send_chat(
            hooks,
            "room",
            game_text(mp::lobby_chat_line(game, watch.room_chat_next), mp::kChatLineBytes)
        );
}

/// Starts watching a match the watch has not seen: no seats loaded and no
/// chat lines yet, its pause, speed and alliances as they are.
///
/// @param[in,out] watch what the watch saw last
/// @param match the match
void begin_match(EventWatch& watch, const oa::World& match) {
    const oa::Game& game = match.game;
    watch.match = &match;
    watch.match_started = false;
    watch.paused = (game.sim_run_flags & kRunFlagPaused) != 0;
    watch.speed = game.requested_speed;
    watch.decided = false;
    watch.results.reset();
    watch.match_chat_next = static_cast<uint16_t>(game.chat_head % OA_CHAT_LINE_COUNT);
    watch.load_progress = {};
    for (uint8_t from = 0; from < OA_PLAYER_COUNT; ++from)
        for (uint8_t to = 0; to < OA_PLAYER_COUNT; ++to)
            watch.alliances[from][to] = game.players[from].alliance[to] != 0 ? 1 : 0;
    watch.local_load = -1;
}

/// Tells whether the sole survivor closed after sending its final scores.
/// Closing removes all its units here, even if this machine is still
/// counting down to defeat. Keep the last result from before that cleanup.
bool winner_closed(const oa::Game& game, const MatchResults& previous) {
    if (!previous.winner || game.local_player_index >= OA_PLAYER_COUNT)
        return false;
    const auto& local = game.players[game.local_player_index];
    for (const auto& seat : previous.seats) {
        if (seat.units == 0 || seat.outcome != "won")
            continue;
        const auto& player = game.players[seat.slot];
        // The last death and the close can arrive in the same frame. Under
        // the commander rule the final figures then rule out a survivor.
        if (game.session_rules != 0 && player.commanders_lost != 0)
            return false;
        return player.index < OA_PLAYER_COUNT && local.economy_processed[player.index] != 0 &&
               !player_seated(player) && player.reject_reason != 0;
    }
    return false;
}

/// Compares the running match with what the watch saw of it last.
///
/// @param[in,out] watch what the watch saw last, watching the match
/// @param screen the screen shown
/// @param hooks where events go
void watch_match(EventWatch& watch, std::string_view screen, const EventHooks& hooks) {
    const oa::Game& game = watch.match->game;
    // Kept while the world is here: the end is reported after it may be gone.
    auto results = match_results(*watch.match);
    if (!watch.results || results.winner || !winner_closed(game, *watch.results))
        watch.results = std::move(results);
    if (!watch.match_started && screen == kMatchScreen) {
        watch.match_started = true;
        send_match_change(hooks, "started");
    }
    for (uint8_t slot = 0; slot < OA_PLAYER_COUNT; ++slot) {
        const oa::Player& player = game.players[slot];
        if (!player_seated(player) || player.load_progress == watch.load_progress[slot])
            continue;
        watch.load_progress[slot] = player.load_progress;
        if (auto event = begin_wanted_event(hooks, event_kind::loaded)) {
            event->key("player");
            event->string(game_text(player.name, sizeof player.name));
            event->key("slot");
            event->integer(slot);
            event->key("progress");
            event->integer(player.load_progress);
            event->key("local");
            event->boolean(player.status == OA_PLAYER_STATUS_LOCAL);
            hooks.send(hooks.context, *event);
        }
    }
    const bool paused = (game.sim_run_flags & kRunFlagPaused) != 0;
    if (paused != watch.paused) {
        watch.paused = paused;
        send_pause(hooks, paused);
    }
    if (game.requested_speed != watch.speed) {
        watch.speed = game.requested_speed;
        send_speed(hooks, game.requested_speed);
    }
    for (uint8_t from = 0; from < OA_PLAYER_COUNT; ++from) {
        const oa::Player& giver = game.players[from];
        for (uint8_t to = 0; to < OA_PLAYER_COUNT; ++to) {
            const uint8_t allied = giver.alliance[to] != 0 ? 1 : 0;
            if (allied == watch.alliances[from][to])
                continue;
            watch.alliances[from][to] = allied;
            const oa::Player& taker = game.players[to];
            if (from == to || !player_seated(giver) || !player_seated(taker))
                continue;
            if (auto event = begin_wanted_event(hooks, event_kind::alliance)) {
                event->key("from");
                event->string(game_text(giver.name, sizeof giver.name));
                event->key("from_slot");
                event->integer(from);
                event->key("to");
                event->string(game_text(taker.name, sizeof taker.name));
                event->key("to_slot");
                event->integer(to);
                event->key("allied");
                event->boolean(allied != 0);
                hooks.send(hooks.context, *event);
            }
        }
    }
    if (!watch.decided && match_decided(game)) {
        watch.decided = true;
        if (auto event = begin_wanted_event(hooks, event_kind::game_over)) {
            event->key("outcome");
            if (const auto outcome = match_outcome(game))
                event->string(*outcome);
            else
                event->null();
            event->key("winner");
            if (const auto winner = match_winner(game))
                event->string(
                    game_text(game.players[*winner].name, sizeof game.players[*winner].name)
                );
            else
                event->null();
            if (watch.results)
                write_result_fields(*event, *watch.results, false);
            hooks.send(hooks.context, *event);
        }
    }
    const auto head = static_cast<uint16_t>(game.chat_head % OA_CHAT_LINE_COUNT);
    for (; watch.match_chat_next != head;
         watch.match_chat_next =
             static_cast<uint16_t>((watch.match_chat_next + 1) % OA_CHAT_LINE_COUNT))
        send_chat(
            hooks,
            "match",
            game_text(game.chat_lines[watch.match_chat_next], oa::sim::messages::text_bytes)
        );
}

/// Stops watching the match, reporting its end when its start was reported.
/// Reads nothing of the match, which may be gone.
///
/// @param[in,out] watch what the watch saw last
/// @param hooks where events go
void end_match(EventWatch& watch, const EventHooks& hooks) {
    if (watch.match_started) {
        auto event = begin_wanted_event(hooks, event_kind::match);
        if (event) {
            event->key("change");
            event->string("ended");
            if (watch.results)
                write_result_fields(*event, *watch.results, true);
            hooks.send(hooks.context, *event);
        }
    }
    watch.match = nullptr;
    watch.match_started = false;
    watch.results.reset();
}

} // namespace

void watch_events(EventWatch& watch, const Observed& now, const EventHooks& hooks) {
    watch_screen(watch, now, hooks);
    watch_room(watch, now.room, hooks);
    if (now.match != watch.match) {
        if (watch.match != nullptr)
            end_match(watch, hooks);
        if (now.match != nullptr)
            begin_match(watch, *now.match);
    }
    if (watch.match != nullptr)
        watch_match(watch, now.screen, hooks);
}

void watch_match_gone(EventWatch& watch, const EventHooks& hooks) {
    if (watch.match != nullptr)
        end_match(watch, hooks);
}

void watch_loading(
    EventWatch& watch,
    const oa::World* match,
    std::span<const uint8_t> rows,
    const EventHooks& hooks
) {
    if (rows.empty())
        return;
    uint32_t sum = 0;
    for (const uint8_t row : rows)
        sum += std::min<uint32_t>(row, kFullProgress);
    const auto progress = static_cast<int32_t>(sum / rows.size());
    if (progress == watch.local_load)
        return;
    watch.local_load = progress;
    auto event = begin_wanted_event(hooks, event_kind::loaded);
    if (!event)
        return;
    const oa::Player* local = nullptr;
    if (match != nullptr && match->game.local_player_index < OA_PLAYER_COUNT &&
        player_seated(match->game.players[match->game.local_player_index]))
        local = &match->game.players[match->game.local_player_index];
    event->key("player");
    if (local != nullptr)
        event->string(game_text(local->name, sizeof local->name));
    else
        event->null();
    event->key("slot");
    if (local != nullptr)
        event->integer(match->game.local_player_index);
    else
        event->null();
    event->key("progress");
    event->integer(progress);
    event->key("local");
    event->boolean(true);
    hooks.send(hooks.context, *event);
}

} // namespace oa::app::automation
