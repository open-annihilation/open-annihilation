// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Brain Lab's match from the outside: a match where every seat is a
// computer player, which the person only watches. This file starts one once
// the main menu is free, runs the lab once a frame, hands each tick's end to
// the streams, reads the inspected unit, and ends the match by its setup's
// end rule. The clock's pause, step and run to a tick are here too: they play
// the match through the game's own steps.

#include "oa/app/brain_lab_desk.hpp"

#include "oa/app/brain_lab/panels.hpp"
#include "oa/app/brain_match.hpp"
#include "oa/app/brain_match/brain_notice.hpp"
#include "oa/data/languages/interface_text.hpp"
#include "oa/data/script_host/script_host.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <iostream>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

namespace oa::app {
namespace {

/// Frames in a row the main menu shows before a due match starts.
constexpr uint32_t kMenuFrames = 2;
/// The most ticks a run to a tick plays in one frame.
constexpr uint32_t kRunTicksAFrame = 600;
/// The real time a run to a tick may spend in one frame, so the window
/// keeps answering.
constexpr std::chrono::milliseconds kRunTimeAFrame{40};

/// Returns a script error as one line.
///
/// @param error the error
/// @return its description, or its message when it has none
std::string described(const oa::data::script_host::ScriptError& error) {
    std::string text = oa::data::script_host::describe(error);
    return text.empty() ? error.message : text;
}

} // namespace

std::string brain_lab_word(std::string_view english, std::initializer_list<BrainLabField> fields) {
    std::string text(oa::data::languages::interface_text(english));
    for (const BrainLabField& field : fields) {
        const std::string mark = "{" + std::string(field.name) + "}";
        const std::size_t at = text.find(mark);
        if (at != std::string::npos)
            text.replace(at, mark.size(), field.value);
    }
    return text;
}

// ---------------------------------------------------------------------------------------------
// The match on screen

bool BrainLabDesk::running() const noexcept {
    return state_.running && hooks_.loaded(hooks_.context);
}

bool BrainLabDesk::collecting() const noexcept {
    return state_.collecting;
}

void BrainLabDesk::forget_match() noexcept {
    // A match being built tears the last one down first, and keeps
    // collecting; a Brain Lab match that ends stops.
    if (state_.running)
        state_.collecting = false;
    state_.running = false;
    state_.ended = false;
    state_.run_to.reset();
    state_.run_to_focused = false;
    state_.inspected = 0;
    state_.replaying = false;
    state_.replay_due.reset();
}

void BrainLabDesk::match_started() noexcept {
    state_.replaying = false;
    state_.running = true;
    state_.ended = false;
}

void BrainLabDesk::start_streams(std::size_t seats) {
    // A headless match prints its report and keeps no streams.
    state_.collecting = hooks_.windowed(hooks_.context);
    state_.streams.reset(seats);
    // Order lines name their units and types from the match being played.
    BrainLabNames names;
    names.context = this;
    names.unit_type = [](void* context, uint16_t slot) {
        const BrainLabHooks& hooks = static_cast<const BrainLabDesk*>(context)->hooks_;
        return hooks.loaded(hooks.context) ? hooks.unit_type(hooks.context, slot) : std::string();
    };
    names.type_name = [](void* context, uint16_t type) {
        const BrainLabHooks& hooks = static_cast<const BrainLabDesk*>(context)->hooks_;
        return hooks.loaded(hooks.context) ? hooks.type_name(hooks.context, type) : std::string();
    };
    state_.streams.set_names(names);
    state_.instructions_seen = {};
    state_.refusals_seen = {};
    state_.cuts_noted = {};
    state_.rests_noted = {};
    state_.debt_notice_tick = 0;
    state_.console_seats = brain_lab_every_seat;
    state_.console_kinds = brain_lab_shown_kinds;
    state_.console_anchor = 0;
    state_.run_to.reset();
    state_.run_to_focused = false;
    state_.run_refusal.clear();
    state_.inspected = 0;
    state_.inspection = BrainLabUnit{};
    state_.inspector_skip = 0;
    ++state_.inspection_revision;
    // The pauses of the match before are gone with it.
    state_.pause_stopped = false;
    state_.pauses_due.clear();
    state_.pauses_due_dropped = 0;
    state_.editor.pauses.clear();
    state_.editor.pauses_dropped = 0;
    ++state_.editor.revision;
}

void BrainLabDesk::start_when_free(BrainLabSetup setup) {
    state_.due = std::move(setup);
    state_.menu_frames = 0;
}

std::vector<BrainLabSeatReading> BrainLabDesk::readings() const {
    std::vector<BrainLabSeatReading> seats;
    if (!hooks_.loaded(hooks_.context))
        return seats;
    seats.resize(std::min(state_.setup.seats.size(), brain_lab_stream_seats));
    hooks_.read_seats(hooks_.context, seats);
    return seats;
}

void BrainLabDesk::advance() {
    if (state_.due || !state_.refusal.empty()) {
        state_.menu_frames = hooks_.menu_free(hooks_.context) ? state_.menu_frames + 1 : 0;
        if (state_.menu_frames < kMenuFrames)
            return;
        state_.menu_frames = 0;
        std::string refused = std::exchange(state_.refusal, {});
        if (refused.empty()) {
            const BrainLabSetup setup = std::move(*state_.due);
            state_.due.reset();
            refused = hooks_.start(hooks_.context, setup);
        }
        if (!refused.empty())
            hooks_.refuse(hooks_.context, refused);
        return;
    }
    if (!running() || state_.ended)
        return;
    // A replay asked for plays the match again from its start.
    if (const std::optional<uint32_t> due = std::exchange(state_.replay_due, std::nullopt)) {
        if (!replay_to(*due).empty() || !running())
            return;
    }
    // Nothing selects a seat's unit, a path no check reaches included.
    if (hooks_.clear_selection != nullptr)
        hooks_.clear_selection(hooks_.context);
    // The panels come back if something closed them, the folders are
    // looked at, a reload asked for is made before the next tick, and a
    // run to a tick plays this frame's batch.
    open_panels();
    watch_folders(false);
    apply_reloads();
    advance_run();
    // A brain.debug.pause made as the match was built, or in the ticks this
    // frame played, opens the editor at its line.
    note_pauses();
    std::ignore = take_stop();
    show_pauses();
    std::vector<uint32_t> live;
    for (const BrainLabSeatReading& seat : readings())
        live.push_back(seat.units);
    const uint32_t tick = hooks_.tick(hooks_.context);
    BrainLabResult result =
        brain_lab_end(state_.setup.seats, live, tick, state_.setup.time_limit, state_.setup.end);
    if (result.reason == BrainLabEnd::going) {
        if (!hooks_.finished(hooks_.context))
            return;
        // The game's own victory rule ended the match first.
        result.reason = BrainLabEnd::game_rules;
    }
    state_.ended = true;
    write_brain_lab_changed(std::cerr, reloads_made());
    std::cerr << "brain lab: end tick " << tick << " winner " << brain_lab_seat_list(result.winners)
              << " reason " << brain_lab_end_word(result.reason) << '\n';
    // A watcher sees no title; the end-of-game screen follows.
    if (!hooks_.finished(hooks_.context))
        hooks_.end(hooks_.context);
}

// ---------------------------------------------------------------------------------------------
// What the match hands over

void BrainLabDesk::take_log(std::string_view text) noexcept {
    if (!collecting())
        return;
    try {
        state_.streams.take_log(text);
    } catch (const std::exception&) {
        // A line kept for the console must not escape into the tick.
    }
}

void BrainLabDesk::take_print(uint8_t player, uint32_t tick, std::string_view line) noexcept {
    if (!collecting())
        return;
    try {
        state_.streams.take_print(player, tick, line);
    } catch (const std::exception&) {
        // A printed line must not escape into the tick.
    }
}

void BrainLabDesk::take_brain_stop(
    uint8_t player, uint32_t tick, const oa::data::script_host::ScriptError& error
) noexcept {
    if (!collecting())
        return;
    try {
        state_.streams.take_stop(player, tick, described(error), error.traceback);
    } catch (const std::exception&) {
        // The stop must not escape into the tick.
    }
}

void BrainLabDesk::pause_for_stop(
    uint8_t player, uint32_t tick, const oa::data::script_host::ScriptError& error
) noexcept {
    if (!collecting())
        return;
    try {
        state_.streams.take_stop_pause(player, tick, error.chunk, error.line, described(error));
    } catch (const std::exception&) {
        // The pause must not escape into the tick.
    }
}

void BrainLabDesk::take_cut(
    uint8_t player, uint32_t tick, const oa::data::script_host::ScriptError& error
) noexcept {
    if (!collecting())
        return;
    try {
        state_.streams.take_cut(player, tick, described(error), error.traceback);
    } catch (const std::exception&) {
        // The cut must not escape into the tick.
    }
}

void BrainLabDesk::note_debts() {
    if (!collecting() || !hooks_.loaded(hooks_.context))
        return;
    const uint32_t tick = hooks_.tick(hooks_.context);
    if (tick < state_.debt_notice_tick + brain_debt_notice_ticks)
        return;
    state_.debt_notice_tick = tick;
    const std::size_t seats = std::min(state_.setup.seats.size(), brain_lab_stream_seats);
    for (std::size_t seat = 0; seat < seats; ++seat) {
        const auto player = static_cast<uint8_t>(seat);
        const oa::sim::brains::SeatDebt debt = hooks_.debt(hooks_.context, player);
        const uint32_t cut = debt.cut_turns - state_.cuts_noted[seat];
        const uint32_t skipped = debt.rested_turns - state_.rests_noted[seat];
        state_.cuts_noted[seat] = debt.cut_turns;
        state_.rests_noted[seat] = debt.rested_turns;
        if (debt.time.count() == 0 && debt.instructions == 0 && cut == 0 && skipped == 0)
            continue;
        hooks_.post(
            hooks_.context,
            brain_debt_notice(
                hooks_.face(hooks_.context, player).name,
                static_cast<uint64_t>(debt.time.count()),
                debt.instructions,
                cut,
                skipped
            )
        );
    }
}

void BrainLabDesk::sample_tick() {
    if (!collecting() || !hooks_.loaded(hooks_.context))
        return;
    const uint32_t tick = hooks_.tick(hooks_.context);
    const std::vector<BrainLabSeatReading> seats = readings();
    for (std::size_t seat = 0; seat < seats.size(); ++seat) {
        const auto player = static_cast<uint8_t>(seat);
        const BrainLabSeatReading& read = seats[seat];
        BrainLabSample sample;
        sample.tick = tick;
        sample.stored = read.stored;
        sample.units = read.units;
        sample.army = read.army;
        sample.brain = !brain_lab_seat_builtin(state_.setup.seats[seat].brain);
        if (sample.brain) {
            uint64_t& seen = state_.instructions_seen[seat];
            sample.instructions = read.instructions >= seen ? read.instructions - seen : 0;
            seen = read.instructions;
            sample.budget = oa::data::script_host::default_tick_allowance;
            note_refusals(player, tick, read);
            if (read.sandbox != nullptr) {
                sample.sandbox = true;
                sample.bank = read.sandbox->bank_balance();
                sample.bank_limit = read.sandbox->bank_limit();
                sample.memory = read.sandbox->memory_in_use();
            }
        }
        state_.streams.take_sample(player, sample);
    }
    // A unit's order lines go once its slot is empty, so a unit that takes
    // the slot later starts with none.
    for (const uint16_t unit : state_.streams.ordered_units())
        if (!hooks_.unit_there(hooks_.context, unit))
            state_.streams.forget_unit(unit);
    read_unit();
}

void BrainLabDesk::note_refusals(uint8_t player, uint32_t tick, const BrainLabSeatReading& read) {
    auto& seen = state_.refusals_seen[player];
    std::string reasons;
    uint64_t count = 0;
    for (std::size_t reason = 0; reason < read.refused.size(); ++reason) {
        // A seat handed back reads no counts; nothing more is refused then.
        const uint64_t now = read.refused[reason];
        if (now <= seen[reason])
            continue;
        const uint64_t more = now - std::exchange(seen[reason], now);
        if (!reasons.empty())
            reasons += ' ';
        reasons += std::string(brain_lab_refusals[reason]) + " " + std::to_string(more);
        count += more;
    }
    if (count > 0)
        state_.streams.take_refusals(
            player, tick, static_cast<uint32_t>(std::min<uint64_t>(count, UINT32_MAX)), reasons
        );
}

// ---------------------------------------------------------------------------------------------
// The unit inspector

uint16_t BrainLabDesk::inspected() const noexcept {
    return running() ? state_.inspected : uint16_t{0};
}

bool BrainLabDesk::marks(uint16_t unit) const noexcept {
    return unit != 0 && unit == inspected();
}

void BrainLabDesk::inspect(uint16_t unit) {
    if (!running())
        return;
    state_.inspected = 0;
    state_.inspection = BrainLabUnit{};
    state_.inspector_skip = 0;
    ++state_.inspection_revision;
    if (unit == 0)
        return;
    BrainLabUnit read;
    if (!hooks_.read_unit(hooks_.context, unit, 0, read))
        return;
    state_.inspected = unit;
    state_.inspection = std::move(read);
    ++state_.inspection_revision;
}

void BrainLabDesk::read_unit() {
    if (!running() || state_.inspected == 0 || state_.inspection.gone)
        return;
    try {
        BrainLabUnit read;
        // A slot emptied, or taken by a unit of another type, no longer holds
        // the unit: its last reading stays.
        if (!hooks_.read_unit(
                hooks_.context, state_.inspected, state_.inspection.type_index, read
            )) {
            state_.inspection.gone = true;
            state_.inspection.gone_tick = hooks_.tick(hooks_.context);
        } else {
            state_.inspection = std::move(read);
        }
        ++state_.inspection_revision;
    } catch (const std::exception&) {
        // A reading that cannot be taken keeps the last one; the match goes on.
    }
}

// ---------------------------------------------------------------------------------------------
// The clock and the views

bool BrainLabDesk::paused() const noexcept {
    return running() && hooks_.paused(hooks_.context);
}

void BrainLabDesk::set_paused(bool paused) {
    if (!running())
        return;
    state_.run_to.reset();
    state_.run_refusal.clear();
    if (paused == this->paused() || hooks_.finished(hooks_.context))
        return;
    // The game's own pause, which its clock holds the match by.
    hooks_.pause(hooks_.context, paused);
}

bool BrainLabDesk::step() {
    // The game menu holds the match, as it does a skirmish.
    if (!running() || hooks_.finished(hooks_.context) || hooks_.blocked(hooks_.context) ||
        hooks_.menu_open(hooks_.context))
        return false;
    set_paused(true);
    if (!paused())
        return false;
    const uint32_t before = hooks_.tick(hooks_.context);
    std::ignore = hooks_.play(hooks_.context, 1, {});
    // One tick runs either way; a pause it made is shown on the next frame.
    std::ignore = take_stop();
    return hooks_.tick(hooks_.context) != before;
}

std::string BrainLabDesk::run_to(uint32_t tick) {
    if (!running())
        return "no Brain Lab match runs";
    const uint32_t now = hooks_.tick(hooks_.context);
    state_.run_refusal.clear();
    // A tick already passed is reached by playing the match again from its
    // start, from the next frame: the press that asks for it is on panels
    // that go with the match. The tick on screen is where the match is.
    if (tick < now) {
        state_.replay_due = tick;
        return {};
    }
    if (tick == now)
        return {};
    set_paused(true);
    state_.run_to = tick;
    return {};
}

void BrainLabDesk::advance_run() {
    if (!running() || !state_.run_to)
        return;
    const uint32_t target = *state_.run_to;
    // The person's pause taken back, or the match over, ends the run.
    if (!paused() || hooks_.finished(hooks_.context) || hooks_.blocked(hooks_.context) ||
        hooks_.decided(hooks_.context)) {
        state_.run_to.reset();
        state_.replaying = false;
        return;
    }
    // The game menu holds the run where it is.
    if (hooks_.menu_open(hooks_.context))
        return;
    const uint32_t now = hooks_.tick(hooks_.context);
    const uint32_t ran =
        target > now
            ? hooks_.play(hooks_.context, std::min(target - now, kRunTicksAFrame), kRunTimeAFrame)
            : 0;
    if (hooks_.tick(hooks_.context) >= target || ran == 0) {
        state_.run_to.reset();
        state_.replaying = false;
    }
}

int32_t BrainLabDesk::viewed() const noexcept {
    return running() ? hooks_.viewed(hooks_.context) : -1;
}

void BrainLabDesk::show_view(int32_t seat) {
    if (!running())
        return;
    const auto seats = static_cast<int32_t>(state_.setup.seats.size());
    hooks_.view(hooks_.context, seat >= 0 && seat < seats ? seat : -1);
}

bool BrainLabDesk::drawing_shown() const noexcept {
    return running() && state_.drawing_shown;
}

void BrainLabDesk::show_drawing(bool shown) {
    if (running())
        state_.drawing_shown = shown;
}

bool BrainLabDesk::action(std::string_view id) {
    if (!running())
        return false;
    if (id == "watch.lab-pause") {
        set_paused(!paused());
        return true;
    }
    if (id == "watch.lab-step") {
        std::ignore = step();
        return true;
    }
    if (id == "watch.lab-run-to") {
        // The field takes the digits, its old ones selected; Enter runs.
        state_.panels_shown = true;
        state_.run_to_focused = true;
        state_.run_to_selected = true;
        return true;
    }
    if (id == "watch.lab-panels") {
        state_.panels_shown = !state_.panels_shown;
        if (!state_.panels_shown)
            state_.run_to_focused = false;
        return true;
    }
    if (id == "watch.lab-whole-map") {
        show_view(-1);
        return true;
    }
    if (id == "watch.lab-drawing") {
        show_drawing(!state_.drawing_shown);
        return true;
    }
    if (id == "watch.lab-reload") {
        std::ignore = ask_reload();
        return true;
    }
    if (id == "watch.lab-editor") {
        if (state_.editor.shown)
            close_editor();
        else
            std::ignore = open_editor(-1);
        return true;
    }
    if (id == "watch.lab-fold" || id == "watch.lab-unfold" || id == "watch.lab-unfold-all") {
        BrainLabKey key = BrainLabKey::unfold_all;
        if (id == "watch.lab-fold")
            key = BrainLabKey::fold;
        else if (id == "watch.lab-unfold")
            key = BrainLabKey::unfold;
        std::ignore = brain_lab_take_key(state_.editor, key, false);
        return true;
    }
    if (id != "watch.lab-next-seat" && id != "watch.lab-previous-seat")
        return false;
    // The views go round: the whole map, then each seat in order.
    const auto views = static_cast<int32_t>(state_.setup.seats.size()) + 1;
    const int32_t view = viewed() + 1;
    const int32_t next =
        id == "watch.lab-next-seat" ? (view + 1) % views : (view + views - 1) % views;
    show_view(next - 1);
    return true;
}

// ---------------------------------------------------------------------------------------------
// The preferences

void BrainLabDesk::keep(std::string_view key, const std::string& value, std::string_view what) {
    try {
        if (hooks_.preference(hooks_.context, key) != value)
            hooks_.keep_preference(hooks_.context, key, value);
    } catch (const std::exception& error) {
        std::cerr << "open-annihilation: brain lab: " << what
                  << " could not be kept: " << error.what() << '\n';
    }
}

} // namespace oa::app
