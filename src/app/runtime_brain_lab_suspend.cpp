// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Stop on errors in a windowed Brain Lab match. A brain's failed turn is
// answered as the turn ends (brain_lab_take_failure): while Stop on errors
// is on, an error with a place in the brain's code suspends the brain
// instead of handing its seat to the engine. The seat plays nothing, the
// match pauses at the end of that tick, and the editor opens at the error's
// line, its words beside it and its traceback listed over the lines. The
// person chooses: Continue, Reload and continue, or Let the engine play;
// the match moving on continues every brain still waiting. Each choice is
// kept with its seat and tick, as a reload is, and a replay, or the match
// played on from one, makes it again as it meets the same error, so it
// reaches the state the match had. A run or a replay heading for the
// error's tick stops there again, for the person to choose again. With
// Stop on errors off, or for an error with no place, the seat is handed
// back during the turn, as in any game, and a replay does the same. A
// suspend is the clock's own pause, and Let the engine play leaves the
// match as Stop on errors off would have.

#include "oa/app/runtime.hpp"

#include "oa/app/brain_lab_editor.hpp"
#include "oa/app/brain_lab_streams.hpp"
#include "oa/data/script_host/script_host.hpp"
#include "oa/sim/brains/seat.hpp"
#include "brain_lab_state.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <iostream>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace oa::app {
namespace {

/// The preference that keeps Stop on errors: `0` while it is off.
constexpr std::string_view kStopPreference = "open-annihilation.brain-lab.stop-on-errors";

constexpr std::string_view kStoppedBy = "Stopped at tick {tick} by an error: {error}";
constexpr std::string_view kContinuedAt = "Continued at tick {tick}.";
constexpr std::string_view kEngineFrom = "The engine plays seat {number} on from tick {tick}.";

/// Returns an error's place and words, as the status line and the report
/// give them.
///
/// @param error the error
/// @return `<path>:<line>: <message>`
std::string error_place(const BrainLabSuspend& error) {
    return error.path + ":" + std::to_string(error.line) + ": " + error.message;
}

/// Returns what was chosen, as the report on the standard error names it.
///
/// @param kind the choice
/// @return continue, reload or engine
std::string_view choice_word(BrainLabChoiceKind kind) noexcept {
    switch (kind) {
    case BrainLabChoiceKind::continued:
        return "continue";
    case BrainLabChoiceKind::reloaded:
        return "reload";
    case BrainLabChoiceKind::engine:
        break;
    }
    return "engine";
}

/// Returns a seat's bit in a set of seats.
///
/// @param seat the seat, from 0
/// @return its bit
BrainLabSeats seat_bit(uint8_t seat) noexcept {
    return static_cast<BrainLabSeats>(1U << seat);
}

/// Returns the choice kept for a seat's failed turn at a tick.
///
/// @param choices the choices kept
/// @param seat the seat, from 0
/// @param tick the tick of the turn
/// @return the choice; none when none was kept
std::optional<BrainLabChoice>
kept_choice(const std::vector<BrainLabChoice>& choices, uint8_t seat, uint32_t tick) {
    for (const BrainLabChoice& choice : choices)
        if (choice.seat == seat && choice.tick == tick)
            return choice;
    return std::nullopt;
}

/// Keeps a choice: the choices after it and the one it replaces go, and so
/// do the reloads a replay had still to make, since the match goes on from
/// here another way.
///
/// @param[in,out] choices the choices kept
/// @param[in,out] reloads the match's reloads
/// @param reloads_made how many of them the match on screen has made
/// @param choice the choice
void keep_choice(
    std::vector<BrainLabChoice>& choices,
    std::vector<BrainLabMadeReload>& reloads,
    std::size_t reloads_made,
    const BrainLabChoice& choice
) {
    std::erase_if(choices, [&](const BrainLabChoice& kept) {
        return kept.tick > choice.tick || (kept.tick == choice.tick && kept.seat == choice.seat);
    });
    choices.push_back(choice);
    reloads.resize(std::min(reloads_made, reloads.size()));
}

} // namespace

std::string brain_lab_stopped_by(const BrainLabSuspend& error) {
    return brain_lab_word(
        kStoppedBy, {{"tick", std::to_string(error.tick)}, {"error", error_place(error)}}
    );
}

oa::sim::brains::FailedTurn Runtime::brain_lab_take_failure(
    uint8_t player, uint32_t tick, const oa::data::script_host::ScriptError& error
) noexcept {
    using oa::sim::brains::FailedTurn;
    if (!brain_lab_running() || !brain_lab_->collecting || player >= brain_lab_stream_seats)
        return FailedTurn::hand_back;
    try {
        BrainLabState& state = *brain_lab_;
        std::string described = oa::data::script_host::describe(error);
        if (described.empty())
            described = error.message;
        // A choice made before for this seat and tick is made again, unless
        // a run or a replay is heading for this tick: it stops here again.
        const bool heading_here = state.run_to && *state.run_to == tick;
        if (const std::optional<BrainLabChoice> before = kept_choice(state.choices, player, tick);
            before && !heading_here) {
            ++state.suspends_passed;
            std::cerr << "brain lab: ran past a suspend of seat " << player + 1 << " at tick "
                      << tick << ": " << choice_word(before->kind) << '\n';
            // The console and the timeline read as they did.
            if (before->asked)
                state.streams.take_suspend(player, tick, described, error.traceback);
            switch (before->kind) {
            case BrainLabChoiceKind::continued:
                if (before->asked)
                    state.streams.take_continue(
                        player, tick, brain_lab_word(kContinuedAt, {{"tick", std::to_string(tick)}})
                    );
                return FailedTurn::play_on;
            case BrainLabChoiceKind::reloaded:
                // The reload kept with it is made before the next tick.
                return FailedTurn::play_on;
            case BrainLabChoiceKind::engine:
                if (before->asked)
                    state.suspend_written =
                        static_cast<BrainLabSeats>(state.suspend_written | seat_bit(player));
                return FailedTurn::hand_back;
            }
        }
        // An error with no place, or Stop on errors off: the engine plays the
        // seat on at once, as in any game, and a replay does the same.
        const bool placed = error.line > 0 && !error.chunk.empty() && error.chunk != "?";
        if (!placed || !brain_lab_stops_on_errors()) {
            keep_choice(
                state.choices,
                state.reloads,
                state.reloads_made,
                {player, tick, BrainLabChoiceKind::engine, false}
            );
            return FailedTurn::hand_back;
        }
        BrainLabSuspend suspend;
        suspend.seat = player;
        suspend.tick = tick;
        suspend.path = error.chunk;
        suspend.line = error.line;
        suspend.message = error.message;
        suspend.traceback = error.traceback;
        state.streams.take_suspend(player, tick, described, error.traceback);
        state.suspend_written =
            static_cast<BrainLabSeats>(state.suspend_written | seat_bit(player));
        std::cerr << "brain lab: suspend of seat " << player + 1 << " at tick " << tick << ": "
                  << error_place(suspend) << '\n';
        try {
            brain_logs_[player].line(tick, "suspended: " + described);
        } catch (const std::exception&) {
            // The seat's log is a note; the suspend stands without it.
        }
        state.suspends_due.push_back(std::move(suspend));
        return FailedTurn::suspend;
    } catch (const std::exception&) {
        // A suspend that cannot be kept is a stop, as in any game.
        return FailedTurn::hand_back;
    }
}

void Runtime::note_brain_lab_suspends() {
    if (!brain_lab_running() || brain_lab_->suspends_due.empty())
        return;
    BrainLabState& state = *brain_lab_;
    // The clock's own pause, which also ends a run or a replay to a tick.
    set_brain_lab_paused(true);
    state.replaying = false;
    state.pause_stopped = true;
    ++state.suspend_stops;
}

void Runtime::continue_brain_lab_suspends() {
    if (!brain_lab_running() || brain_lab_suspended_seats() == 0)
        return;
    BrainLabState& state = *brain_lab_;
    const uint32_t tick = match_->state().game.tick;
    for (uint8_t seat = 0; seat < brain_lab_stream_seats; ++seat) {
        if (!oa::sim::brains::brain_suspended(*match_, seat))
            continue;
        std::ignore = oa::sim::brains::continue_brain(*match_, seat);
        state.suspend_written = static_cast<BrainLabSeats>(state.suspend_written & ~seat_bit(seat));
        state.streams.take_continue(
            seat, tick, brain_lab_word(kContinuedAt, {{"tick", std::to_string(tick)}})
        );
        std::cerr << "brain lab: seat " << seat + 1 << " continues at tick " << tick << '\n';
        keep_choice(
            state.choices,
            state.reloads,
            state.reloads_made,
            {seat, tick, BrainLabChoiceKind::continued, true}
        );
    }
    BrainLabEditor& editor = state.editor;
    editor.errors.clear();
    editor.error_chosen = 0;
    editor.status = brain_lab_word(kContinuedAt, {{"tick", std::to_string(tick)}});
    editor.status_mistake = false;
    ++editor.revision;
}

bool Runtime::choose_brain_lab_suspend(BrainLabChoiceKind kind) {
    if (!brain_lab_running() || brain_lab_->editor.errors.empty())
        return false;
    BrainLabState& state = *brain_lab_;
    BrainLabEditor& editor = state.editor;
    editor.error_chosen = std::min(editor.error_chosen, editor.errors.size() - 1);
    const uint8_t seat = editor.errors[editor.error_chosen].seat;
    const uint32_t tick = match_->state().game.tick;
    // A seat dealt with another way, by a reload, leaves the list.
    if (!oa::sim::brains::brain_suspended(*match_, seat)) {
        settle_brain_lab_suspend(seat, BrainLabChoiceKind::continued, true);
        return false;
    }
    switch (kind) {
    case BrainLabChoiceKind::continued:
        std::ignore = oa::sim::brains::continue_brain(*match_, seat);
        state.suspend_written = static_cast<BrainLabSeats>(state.suspend_written & ~seat_bit(seat));
        state.streams.take_continue(
            seat, tick, brain_lab_word(kContinuedAt, {{"tick", std::to_string(tick)}})
        );
        std::cerr << "brain lab: seat " << seat + 1 << " continues at tick " << tick << '\n';
        break;
    case BrainLabChoiceKind::engine:
        // The stop the seat had waited with: the notice, the red seat and
        // the mark; its lines are the suspend's.
        std::ignore = oa::sim::brains::hand_back_brain(*match_, seat);
        std::cerr << "brain lab: the engine plays seat " << seat + 1 << " on from tick " << tick
                  << '\n';
        break;
    case BrainLabChoiceKind::reloaded: {
        // The editor's changed files are written first; a Lua mistake keeps
        // the brain waiting, the line marked.
        for (std::size_t index = 0; index < editor.buffers.size(); ++index) {
            BrainLabBuffer& buffer = editor.buffers[index];
            if (!brain_lab_changed(buffer))
                continue;
            const std::size_t shown = editor.current;
            editor.current = index;
            const BrainLabSaved saved = save_brain_lab_editor();
            // The file with the mistake stays shown.
            if (saved != BrainLabSaved::saved) {
                ++editor.revision;
                return false;
            }
            editor.current = shown;
        }
        state.suspend_written = static_cast<BrainLabSeats>(state.suspend_written & ~seat_bit(seat));
        state.reload_said.clear();
        // An installed brain is reloaded from its Workbench copy, which the
        // editor makes as it opens on the seat.
        if (!brain_lab_folder_of(seat))
            std::ignore = open_brain_lab_editor(seat);
        std::ignore = reload_brain_lab_seat(seat);
        // Code that could not be read leaves the brain waiting.
        if (oa::sim::brains::brain_suspended(*match_, seat)) {
            state.suspend_written =
                static_cast<BrainLabSeats>(state.suspend_written | seat_bit(seat));
            editor.status = state.reload_said.empty() ? brain_lab_word(brain_lab_not_seated)
                                                      : state.reload_said;
            editor.status_mistake = true;
            ++editor.revision;
            return false;
        }
        std::cerr << "brain lab: seat " << seat + 1 << " reloads and continues at tick " << tick
                  << '\n';
        break;
    }
    }
    settle_brain_lab_suspend(seat, kind, true);
    return true;
}

void Runtime::settle_brain_lab_suspend(uint8_t seat, BrainLabChoiceKind kind, bool run_on) {
    if (!brain_lab_running())
        return;
    BrainLabState& state = *brain_lab_;
    const uint32_t tick = match_->state().game.tick;
    keep_choice(state.choices, state.reloads, state.reloads_made, {seat, tick, kind, true});
    BrainLabEditor& editor = state.editor;
    std::erase_if(editor.errors, [seat](const BrainLabSuspend& error) {
        return error.seat == seat;
    });
    editor.error_chosen = 0;
    ++editor.revision;
    // The next brain still waiting: its line opens, and the match stays paused.
    if (!editor.errors.empty()) {
        const BrainLabSuspend next = editor.errors.front();
        std::ignore = open_brain_lab_source(next.seat, next.path, next.line);
        editor.status = brain_lab_stopped_by(next);
        editor.status_mistake = true;
        editor.focused = false;
        editor.find_focused = false;
        return;
    }
    switch (kind) {
    case BrainLabChoiceKind::continued:
        editor.status = brain_lab_word(kContinuedAt, {{"tick", std::to_string(tick)}});
        break;
    case BrainLabChoiceKind::reloaded:
        editor.status = state.reload_said;
        break;
    case BrainLabChoiceKind::engine:
        editor.status = brain_lab_word(
            kEngineFrom, {{"number", std::to_string(seat + 1)}, {"tick", std::to_string(tick)}}
        );
        break;
    }
    editor.status_mistake = false;
    if (run_on)
        set_brain_lab_paused(false);
}

uint16_t Runtime::brain_lab_suspended_seats() const noexcept {
    if (!brain_lab_running())
        return 0;
    uint16_t seats = 0;
    for (uint8_t seat = 0; seat < brain_lab_stream_seats; ++seat)
        if (oa::sim::brains::brain_suspended(*match_, seat))
            seats = static_cast<uint16_t>(seats | (1U << seat));
    return seats;
}

bool Runtime::brain_lab_stops_on_errors() {
    BrainLabState& state = brain_lab_state();
    if (!state.stop_on_errors_read) {
        state.stop_on_errors_read = true;
        const auto kept = preference_values_.find(std::string(kStopPreference));
        state.stop_on_errors = kept == preference_values_.end() || kept->second != "0";
    }
    return state.stop_on_errors;
}

void Runtime::stop_brain_lab_on_errors(bool stop) {
    BrainLabState& state = brain_lab_state();
    state.stop_on_errors_read = true;
    state.stop_on_errors = stop;
    const std::string key(kStopPreference);
    try {
        const auto kept = preference_values_.find(key);
        if (stop) {
            if (kept == preference_values_.end())
                return;
            preference_values_.erase(kept);
        } else {
            if (kept != preference_values_.end() && kept->second == "0")
                return;
            preference_values_[key] = "0";
        }
        preferences_dirty_ = true;
        save_preferences();
    } catch (const std::exception& error) {
        std::cerr << "open-annihilation: brain lab: Stop on errors could not be kept: "
                  << error.what() << '\n';
    }
}

} // namespace oa::app
