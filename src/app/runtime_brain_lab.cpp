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
#include "oa/app/brain_match.hpp"
#include "oa/core/game_state.h"
#include "oa/core/unit_def.h"
#include "oa/data/languages/interface_text.hpp"
#include "oa/platform/files.hpp"
#include "oa/sim/ai.hpp"
#include "oa/sim/brains/seat.hpp"
#include "oa/ui/frontend_dialogs.hpp"
#include "oa/ui/frontend_state/app_modes.hpp"
#include "brain_lab_state.hpp"
#include "engine_settings_state.hpp"
#include "oa_layer.hpp"

#include <array>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <tuple>
#include <utility>
#include <vector>

namespace oa::app {

namespace {

/// Frames in a row the main menu shows before a due Brain Lab match starts.
constexpr uint32_t kBrainLabMenuFrames = 2;

/// The width of the message box that tells why a Brain Lab match did not start.
constexpr int32_t kBrainLabMessageWidth = 360;

// The words a match that cannot start says, in English; each passes
// through brain_lab_word. A setup file's own mistakes are its format's
// sentences (brain_lab.cpp), as every file format's are.

/// The message box's words, and the status line's.
constexpr std::string_view kCannotStart = "Brain Lab could not start: {reason}";
/// A setup file that cannot be read.
constexpr std::string_view kCannotRead = "{file} cannot be read";
/// A setup file longer than a setup may be.
constexpr std::string_view kSetupTooLong = "{file} is longer than {size} KiB";
/// A setup file's mistake, with the file named.
constexpr std::string_view kSetupMistake = "{file}: {reason}";
/// A seat whose side this game does not have.
constexpr std::string_view kSeatSide =
    "seat {number}: side {side} is not one of this game's {count} sides";
/// A map that is not installed.
constexpr std::string_view kMapNotInstalled = "the map {map} is not installed";
/// A map with fewer start positions than seats.
constexpr std::string_view kMapTooSmall =
    "the map {map} holds {count} start positions, fewer than {seats} seats";
/// A match that could not be built, when nothing more is known.
constexpr std::string_view kMatchNotBuilt = "the match could not be built";
/// A seat whose brain did not take its seat.
constexpr std::string_view kSeatNotSeated = "seat {number}: {brain} was not seated: {reason}";
/// A match whose view could not open.
constexpr std::string_view kViewNotOpen = "the match view could not open";

/// The last path piece of a brain folder. A separator is `/` or `\`.
std::string folder_id(std::string_view folder) {
    std::size_t start = 0;
    for (std::size_t index = 0; index < folder.size(); ++index) {
        if (folder[index] == '/' || folder[index] == '\\')
            start = index + 1;
    }
    if (start >= folder.size())
        return {};
    return std::string(folder.substr(start));
}

int32_t builtin_difficulty(std::string_view level) {
    if (level == "easy")
        return OA_DIFFICULTY_EASY;
    if (level == "medium")
        return OA_DIFFICULTY_MEDIUM;
    return OA_DIFFICULTY_HARD;
}

/// Returns a unit type's unit name, such as ARMSOLAR.
///
/// @param world the match
/// @param type the type's index
/// @return the name; empty for no such type
std::string brain_lab_type_name(const oa::World& world, uint16_t type) {
    if (type == 0 || world.unit_defs == nullptr || type >= world.unit_def_count)
        return {};
    const oa::UnitDef& definition = world.unit_defs[type];
    std::size_t length = 0;
    while (length < sizeof definition.unit_name && definition.unit_name[length] != '\0')
        ++length;
    return std::string(definition.unit_name, length);
}

std::string builtin_level_word(std::string_view level) {
    return brain_record_builtin_level(level);
}

/// Reads a Brain Lab setup file. A brain folder that is not absolute is
/// read from the file's own folder.
///
/// @param name the file, as UTF-8
/// @param[out] error the file's name and what is wrong with it
/// @return the setup, or empty when `error` is set
std::optional<BrainLabSetup> read_brain_lab_file(const std::string& name, std::string& error) {
    const std::filesystem::path file = oa::platform::path_from_utf8(name);
    std::error_code size_error;
    const auto size = std::filesystem::file_size(file, size_error);
    if (size_error) {
        error = brain_lab_word(kCannotRead, {{"file", name}});
        return std::nullopt;
    }
    if (size > brain_lab_setup_most_bytes) {
        error = brain_lab_word(
            kSetupTooLong,
            {{"file", name}, {"size", std::to_string(brain_lab_setup_most_bytes >> 10)}}
        );
        return std::nullopt;
    }
    std::ifstream in(file, std::ios::binary);
    if (!in) {
        error = brain_lab_word(kCannotRead, {{"file", name}});
        return std::nullopt;
    }
    const std::vector<uint8_t> bytes(
        (std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>()
    );
    std::optional<BrainLabSetup> setup =
        read_brain_lab_setup(bytes, oa::platform::path_to_utf8(file.parent_path()), error);
    if (!setup)
        error = brain_lab_word(kSetupMistake, {{"file", name}, {"reason", error}});
    return setup;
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

void Runtime::destroy_brain_lab_state(BrainLabState* state) noexcept {
    delete state;
}

Runtime::BrainLabState& Runtime::brain_lab_state() {
    if (!brain_lab_)
        brain_lab_.reset(new BrainLabState());
    return *brain_lab_;
}

bool Runtime::brain_lab_running() const noexcept {
    return brain_lab_ != nullptr && brain_lab_->running && match_ != nullptr;
}

void Runtime::forget_brain_lab_match() noexcept {
    if (brain_lab_ == nullptr)
        return;
    // A match being built tears the last one down first, and keeps
    // collecting; a Brain Lab match that ends stops.
    if (brain_lab_->running)
        brain_lab_->collecting = false;
    brain_lab_->running = false;
    brain_lab_->ended = false;
    brain_lab_->run_to.reset();
    brain_lab_->run_to_focused = false;
    brain_lab_->inspected = 0;
    brain_lab_->replaying = false;
    brain_lab_->replay_due.reset();
}

void Runtime::start_brain_lab_streams(std::size_t seats) {
    BrainLabState& state = brain_lab_state();
    // A headless match prints its report and keeps no streams.
    state.collecting = !options_.headless_check;
    state.streams.reset(seats);
    // Order lines name their units and types from the match being played.
    BrainLabNames names;
    names.context = this;
    names.unit_type = [](void* context, uint16_t slot) {
        const Runtime& runtime = *static_cast<const Runtime*>(context);
        if (runtime.match_ == nullptr)
            return std::string();
        const oa::World& world = runtime.match_->state();
        if (world.units == nullptr || slot >= world.unit_slot_count)
            return std::string();
        return brain_lab_type_name(world, world.units[slot].type_index);
    };
    names.type_name = [](void* context, uint16_t type) {
        const Runtime& runtime = *static_cast<const Runtime*>(context);
        if (runtime.match_ == nullptr)
            return std::string();
        return brain_lab_type_name(runtime.match_->state(), type);
    };
    state.streams.set_names(names);
    state.instructions_seen = {};
    state.refusals_seen = {};
    state.console_seats = brain_lab_every_seat;
    state.console_kinds = brain_lab_shown_kinds;
    state.console_anchor = 0;
    state.run_to.reset();
    state.run_to_focused = false;
    state.run_refusal.clear();
    state.inspected = 0;
    state.inspection = BrainLabUnit{};
    state.inspector_skip = 0;
    ++state.inspection_revision;
    // The pauses of the match before are gone with it.
    state.pause_stopped = false;
    state.pauses_due.clear();
    state.pauses_due_dropped = 0;
    state.editor.pauses.clear();
    state.editor.pauses_dropped = 0;
    ++state.editor.revision;
}

void Runtime::start_brain_lab_when_free(BrainLabSetup setup) {
    BrainLabState& state = brain_lab_state();
    state.due = std::move(setup);
    state.menu_frames = 0;
}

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
                kSeatSide,
                {{"number", std::to_string(index + 1)},
                 {"side", std::to_string(side)},
                 {"count", std::to_string(side_table_.count)}}
            );
    }

    // Another setup's match starts with the editor closed; a Restart keeps it.
    close_brain_lab_editor();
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
        return brain_lab_word(kMapNotInstalled, {{"map", setup.map}});
    }
    const int32_t capacity = map_player_capacity();
    if (capacity < static_cast<int32_t>(seats)) {
        put_back();
        return brain_lab_word(
            kMapTooSmall,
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
            choice.classic_calls = brain_lab_classic_copy(choice.folder);
        } else {
            choice.id = seat.brain;
        }
        choice.level = seat.level;
        choice.options = seat.options;
        // A replay plays the code the seat started the match with.
        if (replay && brain_lab_ != nullptr && player < brain_lab_->started_packages.size())
            choice.package = brain_lab_->started_packages[player];
        set_brain_seat(player, std::move(choice));
    }
    next_match_seed_ = setup.seed;

    BrainLabState& state = brain_lab_state();
    state.setup = setup;
    state.has_setup = true;
    // A windowed match keeps each seat's lines and samples from its first
    // call: the seats' prints, stops and brain log go to the streams.
    start_brain_lab_streams(seats);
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
        const std::string why = status_.empty() ? brain_lab_word(kMatchNotBuilt) : status_;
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
            kSeatNotSeated,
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
    stamp_brain_lab_seats(replay);
    state.replaying = false;
    // The person watches as a ten-player replay's watcher does: every unit
    // is a radar contact in the whole view, and no seat is theirs.
    match_->set_slotless_viewer(oa::sim::match_runtime::SlotlessViewer::watcher);
    state.running = true;
    state.ended = false;
    enter_match_view();
    if (screen_ != Screen::match) {
        state.collecting = false;
        leave_match();
        return brain_lab_word(kViewNotOpen);
    }
    switch_watched_view(oa::ui::hud::ViewSwitch::own_view);
    open_brain_lab_panels();
    std::cerr << "brain lab: started " << setup.map << " with " << seats << " seats, seed "
              << brain_match_seed_ << '\n';
    return {};
}

void Runtime::restart_brain_lab() {
    if (brain_lab_ == nullptr)
        return;
    // As a skirmish's restart does, the match is built again over the
    // skirmish setup it was started from.
    const BrainLabSetup setup = brain_lab_->setup;
    leave_match();
    const std::string refused = build_brain_lab(setup);
    if (!refused.empty())
        refuse_brain_lab(refused);
}

void Runtime::refuse_brain_lab(std::string_view reason) {
    std::cerr << "brain lab: cannot start: " << reason << '\n';
    const std::string shown = brain_lab_word(kCannotStart, {{"reason", reason}});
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
    if (brain_lab_ == nullptr) {
        if (options_.brain_lab.empty() || options_.headless_check)
            return;
        brain_lab_state();
    }
    BrainLabState& state = *brain_lab_;
    // --brain-lab in a window starts its setup once the main menu is free.
    if (!state.option_taken && !options_.brain_lab.empty() && !options_.headless_check) {
        state.option_taken = true;
        std::string error;
        std::optional<BrainLabSetup> setup = read_brain_lab_file(options_.brain_lab, error);
        if (setup)
            start_brain_lab_when_free(std::move(*setup));
        else
            state.refusal = error;
    }
    if (state.due || !state.refusal.empty()) {
        const bool settled = screen_ == Screen::main_menu && !frame_owned_by_package() &&
                             state_.state == frontend::state_id::main_menu &&
                             oa::ui::frontend_dialogs::dialog_count() == 0 &&
                             !oa_layer().modal_shown(false);
        state.menu_frames = settled ? state.menu_frames + 1 : 0;
        if (state.menu_frames >= kBrainLabMenuFrames && !state.refusal.empty()) {
            const std::string refusal = std::move(state.refusal);
            state.refusal.clear();
            state.menu_frames = 0;
            refuse_brain_lab(refusal);
        } else if (state.menu_frames >= kBrainLabMenuFrames) {
            const BrainLabSetup setup = std::move(*state.due);
            state.due.reset();
            state.menu_frames = 0;
            const std::string refused = start_brain_lab(setup);
            if (!refused.empty())
                refuse_brain_lab(refused);
        }
        return;
    }
    if (!brain_lab_running() || state.ended)
        return;
    // A replay asked for plays the match again from its start.
    if (const std::optional<uint32_t> due = std::exchange(state.replay_due, std::nullopt)) {
        if (!replay_brain_lab_to(*due).empty() || !brain_lab_running())
            return;
    }
    // Nothing selects a seat's unit, a path no check reaches included.
    if (has_local_selection())
        clear_local_selection();
    // The panels come back if something closed them, the folders are
    // looked at, a reload asked for is made before the next tick, and a
    // run to a tick plays this frame's batch.
    open_brain_lab_panels();
    watch_brain_lab_folders(false);
    apply_brain_lab_reloads();
    advance_brain_lab_run();
    // A brain.debug.pause made as the match was built, or in the ticks this
    // frame played, opens the editor at its line.
    note_brain_lab_pauses();
    std::ignore = take_brain_lab_stop();
    show_brain_lab_pauses();
    const std::array<uint32_t, OA_PLAYER_COUNT> live = brain_lab_live_units();
    const uint32_t tick = match_->state().game.tick;
    BrainLabResult result =
        brain_lab_end(state.setup.seats, live, tick, state.setup.time_limit, state.setup.end);
    if (result.reason == BrainLabEnd::going) {
        if (!match_finished_)
            return;
        // The game's own victory rule ended the match first.
        result.reason = BrainLabEnd::game_rules;
    }
    state.ended = true;
    write_brain_lab_changed(std::cerr, brain_lab_reloads_made());
    std::cerr << "brain lab: end tick " << tick << " winner " << brain_lab_seat_list(result.winners)
              << " reason " << brain_lab_end_word(result.reason) << '\n';
    // A watcher sees no title; the end-of-game screen follows.
    if (!match_finished_)
        show_match_outcome(sim::scenario::Outcome::victory);
}

int Runtime::run_headless_brain_lab(std::size_t ticks) {
    std::string error;
    const std::optional<BrainLabSetup> setup = read_brain_lab_file(options_.brain_lab, error);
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
