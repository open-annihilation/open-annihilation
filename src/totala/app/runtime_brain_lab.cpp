// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Brain Lab: a skirmish on this machine alone where every seat is a computer
// player. The person watches it as a watcher of a ten-player replay does,
// with the whole map shown and every unit on radar, and can switch to any
// seat's own view and sight. Nothing the person does selects a seat's units
// or gives them orders. The match ends by its setup's end rule, or by the
// game's own victory rule, and goes to the end-of-game screen.

#include "oa/app/runtime.hpp"

#include "oa/app/brain_lab.hpp"
#include "oa/app/brain_lab_desk.hpp"
#include "oa/app/brain_lab_desk/start_words.hpp"
#include "oa/app/brain_match.hpp"
#include "oa/core/game_state.h"
#include "oa/core/unit_def.h"
#include "oa/data/languages/interface_text.hpp"
#include "oa/platform/files.hpp"
#include "oa/sim/ai.hpp"
#include "oa/sim/brains/seat.hpp"
#include "oa/ui/frontend_dialogs.hpp"
#include "oa/ui/frontend_state/app_modes.hpp"
#include "engine_settings_state.hpp"
#include "oa_layer.hpp"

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
#include <utility>
#include <vector>

namespace oa::app {

namespace {

/// The width of the message box that tells why a Brain Lab match did not start.
constexpr int32_t kBrainLabMessageWidth = 360;

int32_t builtin_difficulty(std::string_view level) {
    if (level == "easy")
        return OA_DIFFICULTY_EASY;
    if (level == "medium")
        return OA_DIFFICULTY_MEDIUM;
    return OA_DIFFICULTY_HARD;
}

std::string builtin_level_word(std::string_view level) {
    return brain_record_builtin_level(level);
}

} // namespace

bool Runtime::computer_seat_side_loaded(int32_t side) const {
    return side_table_.count == 0 || static_cast<uint32_t>(side) < side_table_.count;
}

std::string Runtime::start_brain_lab(const BrainLabSetup& setup) {
    std::string refused;
    if (!check_brain_lab_setup(setup, refused))
        return refused;
    const std::size_t seats = setup.seats.size();
    for (std::size_t index = 0; index < seats; ++index) {
        const int32_t side = setup.seats[index].side;
        if (!computer_seat_side_loaded(side))
            return brain_lab_word(
                brain_lab_start::seat_side,
                {{"number", std::to_string(index + 1)},
                 {"side", std::to_string(side)},
                 {"count", std::to_string(side_table_.count)}}
            );
    }

    // Another setup's match starts with the editor closed; a Restart keeps it.
    brain_lab().close_editor();
    // The skirmish setup is entered as its own button does, so a match that
    // ends goes back to it.
    exercise_click(menu::resource_name(menu::Button::single_player));
    exercise_click(entry::resource_name(entry::Button::skirmish));
    return build_brain_lab(setup);
}

std::string Runtime::build_brain_lab(const BrainLabSetup& setup, bool replay) {
    const std::size_t seats = setup.seats.size();
    // The player's own seats come back once the match ends
    // (keep_player_skirmish_settings), and none of the setup's remembered
    // brains plays: the seats below are Brain Lab's.
    keep_player_skirmish_settings();
    cancel_brain_seats_once();
    const oa::data::brain_library::Seats remembered =
        setup_brain_seats(oa::data::brain_library::Setup::skirmish);
    setup_brain_seats(oa::data::brain_library::Setup::skirmish) = {};
    const std::array<std::optional<BrainSeatChoice>, OA_PLAYER_COUNT> chosen = brain_seat_choices_;
    const auto put_back = [&] {
        brain_seat_choices_ = chosen;
        setup_brain_seats(oa::data::brain_library::Setup::skirmish) = remembered;
        next_match_seed_.reset();
    };

    skirmish_settings_.slot_count = static_cast<int32_t>(seats);
    skirmish_settings_.map_name = setup.map;
    for (std::size_t index = 0; index < skirmish_settings_.slots.size(); ++index) {
        entry::SkirmishSlot& slot = skirmish_settings_.slots[index];
        if (index >= seats) {
            slot.controller = entry::controller::disabled;
            continue;
        }
        slot.controller = entry::controller::computer;
        slot.side = setup.seats[index].side;
        slot.alliance = brain_lab_alliance(setup.seats[index].team);
        slot.color = static_cast<int32_t>(index);
    }
    state_.player_count = static_cast<uint16_t>(seats);
    if (select_map(setup.map) == 0) {
        put_back();
        return brain_lab_word(brain_lab_start::map_not_installed, {{"map", setup.map}});
    }
    const int32_t capacity = map_player_capacity();
    if (capacity < static_cast<int32_t>(seats)) {
        put_back();
        return brain_lab_word(
            brain_lab_start::map_too_small,
            {{"map", setup.map},
             {"count", std::to_string(capacity)},
             {"seats", std::to_string(seats)}}
        );
    }

    for (uint8_t player = 0; player < OA_PLAYER_COUNT; ++player) {
        if (player >= seats || brain_lab_seat_builtin(setup.seats[player].brain)) {
            set_brain_seat(player, std::nullopt);
            continue;
        }
        const BrainLabSeat& seat = setup.seats[player];
        BrainSeatChoice choice;
        if (brain_lab_seat_folder(seat.brain)) {
            choice.folder = oa::platform::path_from_utf8(seat.brain);
            choice.id = folder_id(seat.brain);
            // A Workbench copy of Classic keeps Classic's calls in Brain Lab.
            choice.classic_calls = brain_lab().hooks().classic_copy(this, choice.folder);
        } else {
            choice.id = seat.brain;
        }
        choice.level = seat.level;
        choice.options = seat.options;
        // A replay plays the code the seat started the match with.
        if (replay && player < brain_lab().state().started_packages.size())
            choice.package = brain_lab().state().started_packages[player];
        set_brain_seat(player, std::move(choice));
    }
    next_match_seed_ = setup.seed;

    BrainLabState& state = brain_lab().state();
    state.setup = setup;
    state.has_setup = true;
    // A windowed match keeps each seat's lines and samples from its first
    // call: the seats' prints, stops and brain log go to the streams.
    brain_lab().start_streams(seats);
    try {
        // Only the game's victory rule ends a Brain Lab match early: the
        // first player's defeat is not the person's, who only watches.
        bootstrap_match(
            {.units_per_player = EngineSettingsState::run_unit_limit(*this),
             .defeat_allowed = false,
             .seat_roster = true,
             .run_unit_limit = true}
        );
    } catch (const std::exception& failure) {
        put_back();
        state.collecting = false;
        if (match_)
            leave_match();
        else
            teardown_match();
        return failure.what();
    }
    put_back();
    entry::reset_mission_results(state_);
    state_.pending_signal = frontend::signal_id::proceed;
    if (!match_ || altitude_sight_blocked_) {
        state.collecting = false;
        const std::string why =
            status_.empty() ? brain_lab_word(brain_lab_start::match_not_built) : status_;
        if (match_)
            leave_match();
        return why;
    }

    for (uint8_t player = 0; player < seats; ++player) {
        const BrainLabSeat& seat = setup.seats[player];
        if (brain_lab_seat_builtin(seat.brain))
            continue;
        if (oa::sim::brains::brain_seated(*match_, player) &&
            brain_unseated_reason_[player].empty())
            continue;
        const std::string id =
            brain_unseated_id_[player].empty()
                ? (brain_lab_seat_folder(seat.brain) ? folder_id(seat.brain) : seat.brain)
                : brain_unseated_id_[player];
        const std::string reason = brain_unseated_reason_[player].empty()
                                       ? brain_lab_word(brain_lab_not_seated)
                                       : brain_unseated_reason_[player];
        state.collecting = false;
        leave_match();
        return brain_lab_word(
            brain_lab_start::seat_not_seated,
            {{"number", std::to_string(player + 1)}, {"brain", id}, {"reason", reason}}
        );
    }
    for (uint8_t player = 0; player < seats; ++player) {
        const BrainLabSeat& seat = setup.seats[player];
        if (!brain_lab_seat_builtin(seat.brain))
            continue;
        const auto host = oa::sim::ai::match_computer_host(*match_);
        oa::sim::ai::computer_players_set_difficulty(
            oa::sim::ai::match_computer_players(*match_),
            player,
            builtin_difficulty(seat.level),
            &host
        );
    }

    // A seat's folder as its code was read: a change offers a reload. A
    // match built from its setup has made no reload.
    brain_lab().stamp_seats(replay);
    // The person watches as a ten-player replay's watcher does: every unit
    // is a radar contact in the whole view, and no seat is theirs.
    match_->set_slotless_viewer(oa::sim::match_runtime::SlotlessViewer::watcher);
    brain_lab().match_started();
    enter_match_view();
    if (screen_ != Screen::match) {
        state.collecting = false;
        leave_match();
        return brain_lab_word(brain_lab_start::view_not_open);
    }
    switch_watched_view(oa::ui::hud::ViewSwitch::own_view);
    brain_lab().open_panels();
    std::cerr << "brain lab: started " << setup.map << " with " << seats << " seats, seed "
              << brain_match_seed_ << '\n';
    return {};
}

void Runtime::refuse_brain_lab(std::string_view reason) {
    std::cerr << "brain lab: cannot start: " << reason << '\n';
    const std::string shown = brain_lab_word(brain_lab_start::cannot_start, {{"reason", reason}});
    status_ = shown;
    if (options_.headless_check)
        return;
    // The match is not built; the person is put back on the main menu with
    // the reason, where they asked for it.
    if (screen_ != Screen::main_menu) {
        frontend::reset_to_main_menu(state_, *this);
        set_app_mode(state_, frontend::mode_id::frontend);
        step(frontend::Step::reload_unit_overrides, state_);
        frontend::dispatch(state_, *this, frontend_states_);
    }
    show_frontend_message(
        shown, kBrainLabMessageWidth, entry::message_show_ok, entry::message_fit_width
    );
}

std::array<uint32_t, OA_PLAYER_COUNT> Runtime::brain_lab_live_units() const {
    std::array<uint32_t, OA_PLAYER_COUNT> live{};
    if (!match_)
        return live;
    for (const auto& slot : match_->world().slots) {
        if (slot.unit == nullptr || slot.record.type_index == 0)
            continue;
        const uint8_t owner = slot.record.owner_index;
        if (owner < live.size())
            ++live[owner];
    }
    return live;
}

void Runtime::tick_brain_lab() {
    // --brain-lab in a window starts its setup once the main menu is free.
    if (!brain_lab_option_taken_ && !options_.brain_lab.empty() && !options_.headless_check) {
        brain_lab_option_taken_ = true;
        std::string error;
        std::optional<BrainLabSetup> setup =
            brain_lab_start::read_setup_file(options_.brain_lab, error);
        if (setup)
            brain_lab().start_when_free(std::move(*setup));
        else
            brain_lab().state().refusal = error;
    }
    brain_lab().advance();
}

int Runtime::run_headless_brain_lab(std::size_t ticks) {
    std::string error;
    const std::optional<BrainLabSetup> setup =
        brain_lab_start::read_setup_file(options_.brain_lab, error);
    if (!setup) {
        write_brain_lab_refused(std::cout, error);
        std::cout.flush();
        return 1;
    }
    const std::string refused = start_brain_lab(*setup);
    if (!refused.empty()) {
        bool named = false;
        for (std::size_t player = 0; player < setup->seats.size(); ++player) {
            if (brain_lab_seat_builtin(setup->seats[player].brain) ||
                brain_unseated_reason_[player].empty())
                continue;
            write_brain_lab_unseated(
                std::cout,
                static_cast<int>(player) + 1,
                brain_unseated_id_[player],
                brain_unseated_reason_[player]
            );
            named = true;
        }
        if (!named)
            write_brain_lab_refused(std::cout, refused);
        std::cout.flush();
        return 1;
    }

    const std::size_t seats = setup->seats.size();
    BrainLabResult result;
    for (std::size_t step = 1; step <= ticks; ++step) {
        try {
            step_match_simulation();
        } catch (const std::exception& failure) {
            report_match_tick_error(failure.what());
        }
        result = brain_lab_end(
            setup->seats,
            brain_lab_live_units(),
            match_->state().game.tick,
            setup->time_limit,
            setup->end
        );
        if (result.reason != BrainLabEnd::going)
            break;
        if (match_->outcome() != sim::scenario::Outcome::ongoing) {
            result.reason = BrainLabEnd::game_rules;
            break;
        }
    }
    if (result.reason == BrainLabEnd::going) {
        result.reason = BrainLabEnd::time;
        result.winners = 0;
    }

    const std::array<uint32_t, OA_PLAYER_COUNT> live = brain_lab_live_units();
    write_brain_lab_heading(std::cout, setup->map, seats, brain_match_seed_, ticks);
    for (std::size_t player = 0; player < seats; ++player) {
        const BrainLabSeat& seat = setup->seats[player];
        const int number = static_cast<int>(player) + 1;
        if (brain_lab_seat_builtin(seat.brain))
            write_brain_lab_seat(
                std::cout, number, {}, {}, builtin_level_word(seat.level), seat.side, seat.team
            );
        else
            write_brain_lab_seat(
                std::cout,
                number,
                brain_seat_id_[player],
                brain_seat_version_[player],
                brain_seat_level_[player].empty() ? seat.level : brain_seat_level_[player],
                seat.side,
                seat.team
            );
    }
    write_brain_lab_end(std::cout, match_->state().game.tick, result);
    for (std::size_t player = 0; player < seats; ++player) {
        const oa::Player& record = match_->state().game.players[player];
        const bool builtin = brain_lab_seat_builtin(setup->seats[player].brain);
        const bool stopped = !builtin && brain_seat_stopped_[player];
        std::string status = "playing";
        if (builtin)
            status = "built-in";
        else if (stopped)
            status = "stopped-at " + std::to_string(brain_stop_tick_[player]);
        BrainLabTotals totals;
        totals.units = static_cast<int64_t>(live[player]);
        totals.built = static_cast<int64_t>(record.units_created);
        totals.lost = static_cast<int64_t>(record.losses);
        totals.kills = static_cast<int64_t>(record.kills);
        totals.metal = brain_match_whole(static_cast<double>(record.metal));
        totals.energy = brain_match_whole(static_cast<double>(record.energy));
        totals.metal_produced = brain_match_whole(record.metal_produced_total);
        totals.energy_produced = brain_match_whole(record.energy_produced_total);
        totals.has_instructions = !builtin;
        totals.instructions =
            oa::sim::brains::seat_instructions(*match_, static_cast<uint8_t>(player));
        const int number = static_cast<int>(player) + 1;
        write_brain_lab_totals(std::cout, number, totals, status);
        if (stopped)
            write_brain_lab_stopped(std::cout, number, brain_stop_text_[player]);
    }
    write_brain_lab_digest(std::cout, match_world_digest());
    std::cout.flush();
    const std::string_view reason_word = brain_lab_end_word(result.reason);
    const uint32_t stopped = match_->state().game.tick;
    std::vector<BrainRecordSeat> recorded;
    recorded.reserve(seats);
    for (std::size_t player = 0; player < seats; ++player) {
        BrainRecordSeat row;
        row.seat = static_cast<int>(player) + 1;
        row.team = static_cast<int>(brain_lab_alliance(setup->seats[player].team));
        row.units = live[player];
        row.winner = (result.winners & (uint16_t{1} << player)) != 0;
        row.reason = reason_word;
        row.outcome = brain_record_outcome(row.winner, row.units, row.reason);
        recorded.push_back(row);
    }
    write_brain_record_results(recorded, stopped);
    return 0;
}

} // namespace oa::app
