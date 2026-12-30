// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A two-seat headless skirmish. Each seat is an installed brain, a brain
// folder, or the built-in computer player, on side 0 and side 1 or the sides
// --brain-sides names. The match stops when one seat or neither has units
// left, or after the tick count, and prints a fixed report.
// With --world-shots it writes pictures of the whole map as it plays.

#include "oa/app/runtime.hpp"

#include "oa/app/brain_match.hpp"
#include "oa/app/world_shots.hpp"
#include "oa/core/game_state.h"
#include "oa/platform/files.hpp"
#include "oa/sim/ai.hpp"
#include "oa/sim/brains/seat.hpp"

#include <array>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <iostream>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <tuple>

namespace oa::app {
namespace {

int32_t builtin_difficulty(std::string_view level) {
    if (level == "easy")
        return OA_DIFFICULTY_EASY;
    if (level == "medium")
        return OA_DIFFICULTY_MEDIUM;
    return OA_DIFFICULTY_HARD;
}

} // namespace

void Runtime::seat_two_players(
    std::string_view map_name, int32_t controller, const std::array<int32_t, 2>& sides
) {
    exercise_click(menu::resource_name(menu::Button::single_player));
    exercise_click(entry::resource_name(entry::Button::skirmish));
    // A remembered skirmish seat must not play. The click copied those seats
    // in; drop them, and drop any list already held for the next match.
    // Seating goes through the choices a caller makes next, which the match
    // start reads.
    cancel_brain_seats_once();
    setup_brain_seats(oa::data::brain_library::Setup::skirmish) = {};
    for (uint8_t player = 0; player < OA_PLAYER_COUNT; ++player)
        set_brain_seat(player, std::nullopt);

    skirmish_settings_.slot_count = 2;
    skirmish_settings_.map_name = std::string(map_name);
    for (std::size_t index = 0; index < skirmish_settings_.slots.size(); ++index) {
        entry::SkirmishSlot& slot = skirmish_settings_.slots[index];
        if (index >= sides.size()) {
            slot.controller = entry::controller::disabled;
            continue;
        }
        slot.controller = controller;
        slot.side = sides[index];
        slot.alliance = entry::unassigned_alliance;
        slot.color = static_cast<int32_t>(index);
    }
    state_.player_count = 2;
}

bool Runtime::seat_two_people(std::string_view map_name) {
    constexpr int32_t starting_resources = 1000;
    seat_two_players(map_name, entry::controller::human, {0, 1});
    preferences_.skirmish = {1, 1, 1, 1};
    preferences_.skirmish_location = 1;
    for (std::size_t seat = 0; seat < 2; ++seat) {
        skirmish_settings_.slots[seat].metal = starting_resources;
        skirmish_settings_.slots[seat].energy = starting_resources;
    }
    return select_map(map_name) != 0 && map_player_capacity() >= 2;
}

int Runtime::run_headless_brain_match(std::size_t ticks) {
    std::string parse_error;
    const auto parsed = parse_brain_match(options_.brain_match, options_.brain_levels, parse_error);
    if (!parsed)
        throw std::runtime_error(parse_error);
    const std::array<BrainMatchSeat, 2>& seats = *parsed;
    const auto parsed_sides = parse_brain_sides(options_.brain_sides, parse_error);
    if (!parsed_sides)
        throw std::runtime_error(parse_error);
    const std::array<int32_t, 2>& sides = *parsed_sides;
    // A named side the game does not have is refused before anything starts,
    // by the check a Brain Lab setup's seat is refused by. Sides left out are
    // never refused: in a game of one side the match start puts seat 2 on a
    // side it has, and says so.
    for (std::size_t index = 0; !options_.brain_sides.empty() && index < sides.size(); ++index) {
        if (computer_seat_side_loaded(sides[index]))
            continue;
        write_brain_match_side_lacked(
            std::cout, static_cast<int>(index) + 1, sides[index], side_table_.count
        );
        std::cout.flush();
        return 1;
    }

    seat_two_players(options_.brain_map, entry::controller::computer, sides);
    if (select_map(options_.brain_map) == 0 || map_player_capacity() < 2) {
        write_brain_match_unplayable(std::cout, options_.brain_map);
        std::cout.flush();
        return 1;
    }

    for (uint8_t player = 0; player < 2; ++player) {
        if (brain_match_builtin(seats[player].spec))
            continue;
        BrainSeatChoice choice;
        if (brain_match_folder(seats[player].spec)) {
            choice.folder = oa::platform::path_from_utf8(seats[player].spec);
            choice.id = folder_id(seats[player].spec);
        } else {
            choice.id = seats[player].spec;
        }
        choice.level = seats[player].level;
        choice.turn_millis = options_.brain_match_millis.value_or(0);
        set_brain_seat(player, std::move(choice));
    }

    apply_skirmish_players();
    entry::reset_mission_results(state_);
    state_.pending_signal = frontend::signal_id::proceed;
    if (match_ && !altitude_sight_blocked_)
        enter_match_view();
    if (screen_ != Screen::match || !match_) {
        write_brain_match_unplayable(std::cout, options_.brain_map);
        std::cout.flush();
        return 1;
    }
    select_run_commander();

    bool refused = false;
    for (uint8_t player = 0; player < 2; ++player) {
        if (brain_match_builtin(seats[player].spec))
            continue;
        const bool seated = oa::sim::brains::brain_seated(*match_, player);
        if (seated && brain_unseated_reason_[player].empty())
            continue;
        const std::string id = seat_name(brain_unseated_id_[player], seats[player].spec);
        const std::string reason = brain_unseated_reason_[player].empty()
                                       ? std::string("the brain could not be seated")
                                       : brain_unseated_reason_[player];
        write_brain_match_unseated(std::cout, static_cast<int>(player) + 1, id, reason);
        refused = true;
    }
    if (refused) {
        std::cout.flush();
        return 1;
    }

    for (uint8_t player = 0; player < 2; ++player) {
        if (!brain_match_builtin(seats[player].spec))
            continue;
        const auto host = oa::sim::ai::match_computer_host(*match_);
        oa::sim::ai::computer_players_set_difficulty(
            oa::sim::ai::match_computer_players(*match_),
            player,
            builtin_difficulty(seats[player].level),
            &host
        );
    }

    const auto live_units = [this] {
        std::array<uint32_t, 2> live{};
        for (const auto& slot : match_->world().slots) {
            if (slot.unit == nullptr || slot.record.type_index == 0)
                continue;
            const uint8_t owner = slot.record.owner_index;
            if (owner < live.size())
                ++live[owner];
        }
        return live;
    };

    const uint32_t limit = ticks > UINT32_MAX ? UINT32_MAX : static_cast<uint32_t>(ticks);
    const bool world_shots = !options_.world_shots.empty();
    const uint32_t shot_spacing = options_.world_shot_ticks.value_or(0);
    std::optional<uint32_t> shot_tick;
    if (world_shots)
        begin_world_shots();
    BrainMatchEnd reason = BrainMatchEnd::time;
    uint8_t winner = 255;
    for (std::size_t step = 1; step <= ticks; ++step) {
        try {
            step_match_simulation();
        } catch (const std::exception& failure) {
            report_match_tick_error(failure.what());
        }
        const std::array<uint32_t, 2> live = live_units();
        reason = brain_match_end(live, match_->state().game.tick, limit, winner);
        // A picture between ticks, never inside one: no seat's turn includes it.
        if (const uint32_t played = match_->state().game.tick;
            world_shots && world_shot_due(played, shot_spacing)) {
            shot_tick = played;
            std::ignore = write_world_shot(played);
        }
        if (reason != BrainMatchEnd::going)
            break;
    }
    // The last tick, unless the spacing pictured it already.
    if (const uint32_t last = match_->state().game.tick; world_shots && shot_tick != last)
        std::ignore = write_world_shot(last);
    if (reason == BrainMatchEnd::going) {
        reason = BrainMatchEnd::time;
        winner = 255;
    }

    const std::array<uint32_t, 2> live = live_units();
    BrainMatchReport report;
    report.map = options_.brain_map;
    report.seed = brain_match_seed_;
    report.ticks = ticks;
    report.tick = match_->state().game.tick;
    report.winner = winner;
    report.reason = reason;
    for (uint8_t player = 0; player < 2; ++player) {
        auto& row = report.rows[player];
        row.side = static_cast<int>(match_->state().player_info[player].side);
        row.builtin = brain_match_builtin(seats[player].spec);
        row.level = seats[player].level;
        if (!row.builtin) {
            row.id = seat_name(brain_seat_id_[player], seats[player].spec);
            row.version = brain_seat_version_[player];
            if (!brain_seat_level_[player].empty())
                row.level = brain_seat_level_[player];
            if (brain_seat_stopped_[player]) {
                row.stopped_tick = brain_stop_tick_[player];
                row.stop_reason = brain_stop_text_[player];
            }
        }
        const oa::Player& record = match_->state().game.players[player];
        row.units = live[player];
        row.built = static_cast<int64_t>(record.units_created);
        row.lost = static_cast<int64_t>(record.losses);
        row.kills = static_cast<int64_t>(record.kills);
        row.metal = brain_match_whole(static_cast<double>(record.metal));
        row.energy = brain_match_whole(static_cast<double>(record.energy));
        row.metal_produced = brain_match_whole(record.metal_produced_total);
        row.energy_produced = brain_match_whole(record.energy_produced_total);
        row.instructions = oa::sim::brains::seat_instructions(*match_, player);
    }
    report.digest = match_world_digest();
    write_brain_match_report(std::cout, report);
    std::cout.flush();
    const char* reason_word = end_word(reason);
    const uint32_t stopped = match_->state().game.tick;
    std::array<BrainRecordSeat, 2> recorded{};
    for (uint8_t player = 0; player < 2; ++player) {
        BrainRecordSeat& row = recorded[player];
        row.seat = static_cast<int>(player) + 1;
        // A brain match leaves both seats out of an alliance, so each is its
        // own side. The record names that alliance number.
        row.team = entry::unassigned_alliance;
        row.units = live[player];
        row.winner = winner == player;
        row.reason = reason_word;
        row.outcome = brain_record_outcome(row.winner, row.units, row.reason);
    }
    write_brain_record_results(recorded, stopped);
    return 0;
}

} // namespace oa::app
