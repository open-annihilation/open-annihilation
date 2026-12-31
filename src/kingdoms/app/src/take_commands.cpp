// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

/// @file The commands that let a player take over the units of an ally whose machine has
/// gone silent.

#include "take_commands.hpp"

#include <algorithm>
#include <iterator>
#include <string>
#include <string_view>

#include "lan.hpp"
#include "match_setup.hpp"
#include "oa/kingdoms/core/unit.h"
#include "oa/kingdoms/netgame/control.hpp"
#include "oa/kingdoms/netgame/records/session_records.hpp"
#include "oa/kingdoms/ui/console/commands.hpp"
#include "oa/netgame/recorder_commands.hpp"

namespace oa::kingdoms::app {

namespace records = netgame::records;
using oa::netgame::RecorderCommand;

namespace {

constexpr uint8_t no_seat = OA_KINGDOMS_PLAYER_COUNT;

bool person(const KingdomsPlayer& player) {
    return player.occupied && (player.status == sim::core::tick::seat_mode_local ||
                               player.status == sim::core::tick::behind_seat_status);
}

/// Says a line to every player, this machine's included.
void tell_everyone(Setup& state, const std::string& line) {
    constexpr uint8_t rule_channel = 4;
    const auto& game = state.game;
    for (const auto& player : game.players)
        if (player.occupied && player.status == sim::core::tick::behind_seat_status &&
            player.index < no_seat && !(state.room && state.room->computer(player.index)))
            records::net_send_chat(state.session, player, line);
    state.session.hooks.chat(state.session.hooks.context, line, rule_channel, 0, game.local_seat);
}

/// Whether a unit was destroyed. One that plays its death stays on the map, and on another
/// machine than its owner's it can still have health.
bool destroyed(const KingdomsUnit& unit) {
    return unit.health <= 0 || (unit.flags & OA_KINGDOMS_UNIT_DYING) != 0;
}

/// Whether the seat's player lets this machine's take their units: they said so, or are allied.
bool grants(const Setup& state, uint8_t seat) {
    const auto& game = state.game;
    return state.takes.granted[seat] || game.players[seat].allied[game.local_seat] != 0;
}

/// The silent player a take is for: the one it names, and the first of them without a name.
/// Only an election reads names. A whole name goes before the start of one.
///
/// @param state the match
/// @param command the take as typed
/// @param granted whether only players who let this machine's take their units count
uint8_t
silent_player(const Setup& state, const oa::netgame::RecorderCommandLine& command, bool granted) {
    using oa::netgame::RecorderNameMatch;
    const auto& game = state.game;
    const auto typed = state.mod_rules.sharing.take_election.enabled
                           ? oa::netgame::recorder_arguments_as_name(command)
                           : std::string_view{};
    uint8_t found = no_seat;
    for (uint8_t seat = 0; seat < no_seat; ++seat) {
        if (seat == game.local_seat || state.room->watching(seat) ||
            state.room->silent_ms(seat) <= take_silence_ms || (granted && !grants(state, seat)))
            continue;
        if (typed.empty())
            return seat;
        const std::string_view name(game.players[seat].name);
        const auto match = oa::netgame::recorder_name_match(typed, name.data(), name.size());
        if (match == RecorderNameMatch::whole)
            return seat;
        if (match == RecorderNameMatch::start && found == no_seat)
            found = seat;
    }
    return found;
}

/// The first other player whose monarch is falling, under sharing.take-requires-live-commander.
uint8_t falling_monarch(const Setup& state) {
    const auto& game = state.game;
    for (uint8_t seat = 0; seat < no_seat; ++seat) {
        const auto& player = game.players[seat];
        if (seat == game.local_seat || !player.occupied || player.units_begin == 0)
            continue;
        for (uint32_t slot = player.units_begin; slot <= player.units_end; ++slot) {
            const auto& unit = state.env.units[slot];
            if ((unit.flags & OA_KINGDOMS_UNIT_ALIVE) != 0 && destroyed(unit) &&
                (state.definitions.at(unit.def).capability_flags & OA_KINGDOMS_CAP_COMMANDER) != 0)
                return seat;
        }
    }
    return no_seat;
}

/// The wait between a claim and the take: none without sharing.take-election.
uint32_t settle_ticks(const Setup& state) {
    const auto& election = state.mod_rules.sharing.take_election;
    return election.enabled ? static_cast<uint32_t>(election.settle_ticks) : 0;
}

void claim(Setup& state, uint8_t by, uint8_t silent) {
    auto& takes = state.takes;
    if (!takes.waiting) {
        std::ranges::fill(takes.claimed, false);
        takes.silent = silent;
        takes.due = state.game.sim_tick + settle_ticks(state);
        takes.waiting = true;
    }
    takes.claimed[by] = true;
}

/// Hands every finished unit of the silent player over and puts the player out of the match.
void take_units(Setup& state, uint8_t from, bool with_monarch) {
    auto& game = state.game;
    auto& silent = game.players[from];
    auto& taker = game.players[game.local_seat];
    tell_everyone(state, std::string(taker.name) + " taking " + silent.name + "s units");
    uint32_t taken = 0;
    for (uint32_t slot = silent.units_begin; slot != 0 && slot <= silent.units_end; ++slot) {
        auto& unit = state.env.units[slot];
        if ((unit.flags & OA_KINGDOMS_UNIT_ALIVE) == 0 || destroyed(unit) ||
            unit.build_remaining > 0.0F)
            continue;
        const auto& def = state.definitions.at(unit.def);
        if (!with_monarch && (def.capability_flags & OA_KINGDOMS_CAP_COMMANDER) != 0)
            continue;
        if (match_calls::convert_unit(&state, unit, taker, 0) != 0)
            ++taken;
    }
    *state.report << "Took " << taken << " units of seat " << +from << " at tick " << game.sim_tick
                  << ".\n";
    (void)records::net_send_reject(
        state.room->session(), silent.directplay_id, netgame::control::stall_reject_reason
    );
}

bool available(const Setup& state) {
    const auto& rule = state.mod_rules.sharing.recorder_take_give;
    return rule.enabled && rule.available && state.room != nullptr;
}

/// Whether the command's words name the player.
bool names(const oa::netgame::RecorderCommandLine& command, const KingdomsPlayer& player) {
    const std::string_view name(player.name);
    return oa::netgame::recorder_arguments_name(command, name.data(), name.size());
}

} // namespace

bool say_take_command(Setup& state, std::string_view text) {
    if (!available(state))
        return true;
    const auto command = oa::netgame::parse_recorder_command(std::string(text).c_str());
    if (command.command != RecorderCommand::take &&
        command.command != RecorderCommand::take_commander)
        return true;
    const auto refuse = [&](const std::string& line) {
        ui::console::console_notice(state.commands.state, line.c_str());
        return false;
    };
    const auto& players = state.game.players;
    if (state.mod_rules.sharing.take_requires_live_commander.enabled)
        if (const auto seat = falling_monarch(state); seat != no_seat)
            return refuse(
                std::string("Cannot take ") + players[seat].name +
                ": their monarch has been destroyed."
            );
    if (state.takes.waiting)
        return refuse(
            std::string(
                state.takes.claimed[state.game.local_seat] ? "You are already taking "
                                                           : "Another player is taking "
            ) +
            players[state.takes.silent].name + "s units."
        );
    const auto silent = silent_player(state, command, true);
    if (silent == no_seat)
        return refuse("There are no units to take.");
    state.takes.with_monarch = command.command == RecorderCommand::take_commander;
    claim(state, state.game.local_seat, silent);
    return true;
}

void hear_take_command(Setup& state, uint8_t sender, std::string_view line) {
    if (!available(state) || sender >= no_seat || sender == state.game.local_seat)
        return;
    const auto& from = state.game.players[sender];
    const std::string opening = std::string(from.name) + ": ";
    if (!line.starts_with(opening))
        return;
    const std::string text(line.substr(opening.size()));
    const auto command = oa::netgame::parse_recorder_command(text.c_str());
    const auto& self = state.game.players[state.game.local_seat];
    auto& takes = state.takes;
    switch (command.command) {
    case RecorderCommand::give:
        if (!names(command, self))
            return;
        takes.granted[sender] = true;
        tell_everyone(state, std::string(self.name) + " ready to take units from " + from.name);
        return;
    case RecorderCommand::stop_give:
        if (!names(command, self))
            return;
        takes.granted[sender] = false;
        tell_everyone(
            state, std::string(self.name) + " barred from taking units from " + from.name
        );
        return;
    case RecorderCommand::take:
    case RecorderCommand::take_commander:
        // Only an election weighs one player's claim against another's.
        if (settle_ticks(state) == 0)
            return;
        if (takes.waiting) {
            takes.claimed[sender] = true;
            return;
        }
        if (const auto seat = silent_player(state, command, false); seat != no_seat)
            claim(state, sender, seat);
        return;
    default:
        return;
    }
}

void step_take_command(Setup& state) {
    auto& takes = state.takes;
    if (!takes.waiting || state.game.sim_tick < takes.due)
        return;
    takes.waiting = false;
    const auto& players = state.game.players;
    if (!person(players[takes.silent]) || state.room->silent_ms(takes.silent) <= take_silence_ms)
        return;
    // Each machine numbers the seats from its own player, so the players' ids decide.
    uint8_t winner = no_seat;
    for (uint8_t seat = 0; seat < no_seat; ++seat)
        if (takes.claimed[seat] && person(players[seat]) && seat != takes.silent &&
            (winner == no_seat || players[seat].directplay_id < players[winner].directplay_id))
            winner = seat;
    if (winner == state.game.local_seat) {
        takes.granted[takes.silent] = false;
        take_units(state, takes.silent, takes.with_monarch);
    } else if (winner != no_seat && takes.claimed[state.game.local_seat]) {
        ui::console::console_notice(
            state.commands.state,
            (std::string(players[winner].name) + " is taking " + players[takes.silent].name +
             "s units.")
                .c_str()
        );
    }
}

} // namespace oa::kingdoms::app
