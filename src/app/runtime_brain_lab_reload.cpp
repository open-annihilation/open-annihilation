// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Brain Lab's folder watching and reload. Each seat that plays a brain from
// a folder (a Workbench copy among them) is watched: when its files differ
// from those its code was read from, the clock's Reload brain lights up. A
// reload is made between two ticks: the running code's save() is called,
// the folder's code is seated, and start(saved) is called
// (oa::sim::brains::reload_brain). Code that cannot be read, or whose
// manifest no longer offers the seat's level or options, is not reloaded:
// the old code plays on, and the match is as it was. New code that does not
// load, or whose fits or start fails, leaves the seat to the built-in player.
// From the first reload on, the match no longer repeats from its setup: the
// clock strip says so, and the report on the standard error names each
// reload. The editor's files are read again when another editor changes
// them, unless they have changes of their own.
//
// Replay to here plays the match again from tick 0 to a tick: the seed it
// played, the code each seat started with, kept as it was read, each
// reload made again at its tick with the code it seated, and each choice
// made for a failed turn made again (runtime_brain_lab_suspend.cpp). Brains repeat
// themselves on one machine, so the replay reaches the same state. The
// person's camera, seat view and console filters stay as they were, and
// Reload brain lights up only for files changed since the last reload: a
// replay seats older code, but the folders are compared with the code the
// person last loaded.

#include "oa/app/runtime.hpp"

#include "oa/app/brain_lab.hpp"
#include "oa/app/brain_lab_editor.hpp"
#include "oa/app/brain_seats.hpp"
#include "oa/data/languages/interface_text.hpp"
#include "oa/data/script_host/script_host.hpp"
#include "oa/platform/files.hpp"
#include "oa/sim/brains/seat.hpp"
#include "brain_lab_state.hpp"

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <iostream>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

namespace oa::app {
namespace {

/// How often the brains' folders are looked at.
constexpr std::chrono::milliseconds kWatchEvery{500};

constexpr std::string_view kReloadedAt = "Reloaded at tick {tick}.";
constexpr std::string_view kNotReloaded = "Not reloaded at tick {tick}: {reason}";
constexpr std::string_view kKeptChanges = "{file} changed on disk. Your changes are kept.";
/// Why a reload did not read the brain, when nothing more is known.
constexpr std::string_view kNotRead = "the brain could not be read";

/// Returns one of the interface's words in the language shown.
///
/// @param english the word, in English
/// @return its translation, or the English
std::string lab_word(std::string_view english) {
    return std::string(oa::data::languages::interface_text(english));
}

/// Returns a text with a mark such as `{tick}` replaced by a value.
///
/// @param text the text
/// @param mark the mark
/// @param value what takes its place
/// @return the text with the value in it
std::string filled(std::string text, std::string_view mark, std::string_view value) {
    const std::size_t at = text.find(mark);
    if (at != std::string::npos)
        text.replace(at, mark.size(), value);
    return text;
}

/// Returns what a save came to, as the report names it.
///
/// @param saved what save came to
/// @return stored, omitted, absent or failed
std::string_view save_word(oa::sim::brains::SaveOutcome saved) noexcept {
    switch (saved) {
    case oa::sim::brains::SaveOutcome::stored:
        return "stored";
    case oa::sim::brains::SaveOutcome::omitted:
        return "omitted";
    case oa::sim::brains::SaveOutcome::failed:
        return "failed";
    case oa::sim::brains::SaveOutcome::absent:
        break;
    }
    return "absent";
}

/// Returns why a seating failed, as one sentence.
///
/// @param outcome the seating
/// @return the refusal, the script error, or a general sentence
std::string seat_failure(const oa::sim::brains::SeatOutcome& outcome) {
    if (outcome.reason[0] != '\0')
        return std::string(outcome.reason.data());
    std::string described = oa::data::script_host::describe(outcome.error);
    if (!described.empty())
        return described;
    return lab_word(brain_lab_not_seated);
}

/// Returns the seat a reload asks a brain's code for: the setup's level and
/// options for the seat.
///
/// @param installed the code read
/// @param seat the setup's seat
/// @return the choice
BrainSeatChoice seat_choice(const InstalledBrain& installed, const BrainLabSeat& seat) {
    BrainSeatChoice choice;
    choice.id = installed.manifest.id;
    choice.level = seat.level;
    choice.options = seat.options;
    return choice;
}

} // namespace

std::optional<std::filesystem::path> Runtime::brain_lab_folder_of(std::size_t seat) const {
    if (brain_lab_ == nullptr || seat >= brain_lab_->setup.seats.size())
        return std::nullopt;
    const std::string& brain = brain_lab_->setup.seats[seat].brain;
    if (!brain_lab_seat_folder(brain))
        return std::nullopt;
    return oa::platform::path_from_utf8(brain);
}

void Runtime::stamp_brain_lab_seats(bool replay) {
    BrainLabState& state = brain_lab_state();
    state.reload_offered = 0;
    state.reload_asked = 0;
    state.reloads_made = 0;
    state.watched = std::chrono::steady_clock::now();
    // A replay plays the code the match started with and makes its reloads
    // again at their ticks. The folders are still compared with the code
    // the person last loaded, at the start or the last reload made, so a
    // replay offers no reload for files that have not changed since.
    if (replay)
        return;
    state.seated_stamps = {};
    state.started_packages = {};
    for (std::size_t seat = 0; seat < state.setup.seats.size() && seat < brain_lab_stream_seats;
         ++seat) {
        if (const std::optional<std::filesystem::path> folder = brain_lab_folder_of(seat))
            state.seated_stamps[seat] = brain_lab_folder_stamp(*folder);
        if (seat < brain_seat_packages_.size())
            state.started_packages[seat] = brain_seat_packages_[seat];
    }
    state.started_stamps = state.seated_stamps;
    state.started_seed = brain_match_seed_;
    state.reloads.clear();
    state.choices.clear();
}

void Runtime::watch_brain_lab_folders(bool now) {
    if (!brain_lab_running())
        return;
    BrainLabState& state = *brain_lab_;
    const auto at = std::chrono::steady_clock::now();
    if (!now && at - state.watched < kWatchEvery)
        return;
    state.watched = at;
    // Each folder is looked at once, however many seats play it.
    std::vector<std::pair<std::filesystem::path, BrainLabFolderStamp>> looked;
    const auto stamp_of = [&](const std::filesystem::path& folder) -> const BrainLabFolderStamp& {
        for (const auto& [seen, stamp] : looked)
            if (seen == folder)
                return stamp;
        looked.emplace_back(folder, brain_lab_folder_stamp(folder));
        return looked.back().second;
    };
    BrainLabSeats offered = 0;
    for (std::size_t seat = 0; seat < state.setup.seats.size() && seat < brain_lab_stream_seats;
         ++seat) {
        const std::optional<std::filesystem::path> folder = brain_lab_folder_of(seat);
        if (folder && stamp_of(*folder) != state.seated_stamps[seat])
            offered = static_cast<BrainLabSeats>(offered | (1U << seat));
    }
    state.reload_offered = offered;

    // The editor's files changed in another editor come in, unless they
    // have changes of their own.
    BrainLabEditor& editor = state.editor;
    if (editor.folder.empty())
        return;
    const BrainLabFolderStamp& stamp = stamp_of(editor.folder);
    if (stamp == editor.stamp)
        return;
    editor.stamp = stamp;
    std::string error;
    std::vector<std::string> files = brain_lab_folder_files(editor.folder, error, editor.words);
    if (error.empty())
        editor.files = std::move(files);
    const std::vector<std::string> kept = brain_lab_read_changed(editor);
    if (!kept.empty()) {
        editor.status = filled(lab_word(kKeptChanges), "{file}", kept.front());
        editor.status_mistake = true;
    }
    ++editor.revision;
}

bool Runtime::ask_brain_lab_reload() {
    if (!brain_lab_running())
        return false;
    BrainLabState& state = *brain_lab_;
    watch_brain_lab_folders(true);
    if (state.reload_offered == 0)
        return false;
    state.reload_asked = static_cast<BrainLabSeats>(state.reload_asked | state.reload_offered);
    return true;
}

void Runtime::apply_brain_lab_reloads() {
    if (!brain_lab_running() || brain_lab_->reload_asked == 0)
        return;
    BrainLabState& state = *brain_lab_;
    const BrainLabSeats asked = state.reload_asked;
    state.reload_asked = 0;
    for (std::size_t seat = 0; seat < brain_lab_stream_seats; ++seat) {
        if ((asked & (1U << seat)) == 0)
            continue;
        const auto reloaded = static_cast<uint8_t>(seat);
        // A brain an error suspended is reloaded as Reload and continue
        // does, but the match stays as it is, paused.
        const bool waited = oa::sim::brains::brain_suspended(*match_, reloaded);
        if (waited)
            state.suspend_written =
                static_cast<BrainLabSeats>(state.suspend_written & ~(1U << seat));
        std::ignore = reload_brain_lab_seat(reloaded);
        if (waited && !oa::sim::brains::brain_suspended(*match_, reloaded))
            settle_brain_lab_suspend(reloaded, BrainLabChoiceKind::reloaded, false);
        else if (waited)
            state.suspend_written =
                static_cast<BrainLabSeats>(state.suspend_written | (1U << seat));
    }
}

bool Runtime::reload_brain_lab_seat(uint8_t seat) {
    if (!brain_lab_running() || seat >= brain_lab_->setup.seats.size())
        return false;
    BrainLabState& state = *brain_lab_;
    const std::optional<std::filesystem::path> folder = brain_lab_folder_of(seat);
    if (!folder)
        return false;
    const uint32_t tick = match_->state().game.tick;
    // The folder as it is when its code is read: a later change offers
    // another reload.
    BrainLabMadeReload made;
    made.reload = {seat, tick};
    made.seat = state.setup.seats[seat];
    made.stamp = brain_lab_folder_stamp(*folder);
    made.classic_calls = brain_lab_classic_copy(*folder);
    const std::string id = oa::platform::path_to_utf8(folder->filename());
    std::string error;
    try {
        std::optional<InstalledBrain> installed =
            read_installed_brain(folder->parent_path(), id, error);
        // A manifest that no longer offers the seat's level or options is
        // no more use to the seat than one that cannot be read.
        ResolvedSeat resolved;
        if (!installed) {
            if (error.empty())
                error = lab_word(kNotRead);
        } else if (!resolve_seat(*installed, seat_choice(*installed, made.seat), resolved, error)) {
            if (error.empty())
                error = lab_word(brain_lab_not_seated);
        } else {
            made.package = std::make_shared<const InstalledBrain>(std::move(*installed));
        }
    } catch (const std::exception& failure) {
        error = failure.what();
    }
    // Code that cannot be read is not reloaded: the old code plays on, and
    // the match is not changed by it.
    if (!made.package) {
        write_brain_lab_reload(std::cerr, seat + 1, tick, id, {}, "absent", 0, error);
        state.reload_said = filled(
            filled(lab_word(kNotReloaded), "{tick}", std::to_string(tick)), "{reason}", error
        );
        state.streams.take_reload(seat, tick, state.reload_said, false);
        state.seated_stamps[seat] = made.stamp;
        state.reload_offered = static_cast<BrainLabSeats>(state.reload_offered & ~(1U << seat));
        return false;
    }
    // A reload made now replaces the reloads a replay had still to make:
    // the match goes on from here another way. Its folder is the one later
    // changes are compared with.
    state.reloads.resize(state.reloads_made);
    state.reloads.push_back(made);
    state.reloads_made = state.reloads.size();
    std::erase_if(state.choices, [tick](const BrainLabChoice& choice) {
        return choice.tick > tick;
    });
    state.seated_stamps[seat] = made.stamp;
    state.reload_offered = static_cast<BrainLabSeats>(state.reload_offered & ~(1U << seat));
    return make_brain_lab_reload(state.reloads.back());
}

bool Runtime::make_brain_lab_reload(const BrainLabMadeReload& made) {
    BrainLabState& state = *brain_lab_;
    const uint8_t seat = made.reload.seat;
    const uint32_t tick = made.reload.tick;
    const InstalledBrain& installed = *made.package;
    std::string error;
    ResolvedSeat resolved;
    std::string failure;
    oa::sim::brains::ReloadOutcome outcome;
    bool asked = false; // the match was asked to seat the code
    try {
        // reload_brain_lab_seat resolved the seat before it kept the reload,
        // and a replay makes it again with the same code and seat.
        if (!resolve_seat(installed, seat_choice(installed, made.seat), resolved, error)) {
            failure = error.empty() ? lab_word(brain_lab_not_seated) : error;
        } else {
            std::vector<oa::sim::brains::PackageFile> files;
            std::vector<oa::sim::brains::OptionValue> options;
            std::vector<oa::sim::brains::NetworkFile> networks;
            oa::sim::brains::SeatSpec spec =
                seat_spec(seat, installed, resolved, files, options, networks);
            spec.classic_calls = made.classic_calls;
            asked = true;
            outcome = oa::sim::brains::reload_brain(*match_, spec);
            if (outcome.seated.result != oa::sim::brains::SeatResult::seated)
                failure = seat_failure(outcome.seated);
        }
    } catch (const std::exception& thrown) {
        failure = thrown.what();
    }
    write_brain_lab_reload(
        std::cerr,
        seat + 1,
        tick,
        installed.manifest.id,
        resolved.version,
        save_word(outcome.saved),
        outcome.saved_bytes,
        failure
    );
    const std::string not_reloaded =
        filled(filled(lab_word(kNotReloaded), "{tick}", std::to_string(tick)), "{reason}", failure);
    state.reload_said = failure.empty()
                            ? filled(lab_word(kReloadedAt), "{tick}", std::to_string(tick))
                            : not_reloaded;
    // Code refused before the old seat was closed leaves the seat as it was:
    // the old code, or the built-in player after a stop, plays on.
    if (!failure.empty() && (!asked || oa::sim::brains::brain_seated(*match_, seat))) {
        state.streams.take_reload(seat, tick, not_reloaded, false);
        return false;
    }
    brain_seat_id_[seat] = installed.manifest.id;
    brain_seat_version_[seat] = resolved.version;
    brain_seat_level_[seat] = resolved.level;
    try {
        brain_logs_[seat].line(
            tick, "reloaded " + resolved.version + ", save " + std::string(save_word(outcome.saved))
        );
    } catch (const std::exception&) {
        // The seat's log is a note; the reload stands without it.
    }
    if (failure.empty()) {
        brain_seat_stopped_[seat] = false;
        brain_stop_tick_[seat] = 0;
        brain_stop_text_[seat].clear();
        state.streams.take_reload(
            seat, tick, filled(lab_word(kReloadedAt), "{tick}", std::to_string(tick)), true
        );
        return true;
    }
    // The new code did not take the seat: the built-in player plays it, and
    // its mistake shows as a stop, whose source a click opens. A suspend the
    // old code waited in ends with it.
    state.streams.take_reload(seat, tick, not_reloaded, false);
    if (outcome.seated.error.kind != oa::data::script_host::ErrorKind::none)
        brain_lab_take_stop(seat, tick, outcome.seated.error);
    else if (state.streams.totals(seat).suspended)
        state.streams.take_stop(seat, tick, failure, {}, false);
    report_unseated_brain(seat, installed.manifest.name, outcome.seated);
    brain_seat_stopped_[seat] = true;
    brain_stop_tick_[seat] = tick;
    brain_stop_text_[seat] = failure;
    return false;
}

void Runtime::replay_brain_lab_reloads() {
    if (!brain_lab_running())
        return;
    BrainLabState& state = *brain_lab_;
    const uint32_t tick = match_->state().game.tick;
    while (state.reloads_made < state.reloads.size() &&
           state.reloads[state.reloads_made].reload.tick <= tick) {
        const BrainLabMadeReload& made = state.reloads[state.reloads_made];
        ++state.reloads_made;
        std::ignore = make_brain_lab_reload(made);
    }
}

std::vector<BrainLabReload> Runtime::brain_lab_reloads_made() const {
    std::vector<BrainLabReload> made;
    if (brain_lab_ == nullptr)
        return made;
    for (std::size_t index = 0;
         index < brain_lab_->reloads_made && index < brain_lab_->reloads.size();
         ++index)
        made.push_back(brain_lab_->reloads[index].reload);
    return made;
}

std::string Runtime::replay_brain_lab_to(uint32_t tick) {
    if (!brain_lab_running())
        return "no Brain Lab match runs";
    BrainLabState& state = *brain_lab_;
    // The match is played again as it was: its seed, the code each seat
    // started with, and its reloads at their ticks. The setup stays as the
    // person has it, for a Restart, and so do the camera, the seat's view
    // and the console's filters.
    const BrainLabSetup kept = state.setup;
    BrainLabSetup played = state.setup;
    played.seed = state.started_seed;
    const std::array<double, 2> place = match_view_place();
    const float zoom = match_zoom_;
    const float zoom_target = match_zoom_target_;
    const int32_t viewed = brain_lab_viewed();
    const BrainLabSeats console_seats = state.console_seats;
    const BrainLabKinds console_kinds = state.console_kinds;
    std::cerr << "brain lab: replay to tick " << tick << '\n';
    leave_match();
    const std::string refused = build_brain_lab(played, true);
    state.setup = kept;
    ++state.replays;
    if (!refused.empty()) {
        refuse_brain_lab(refused);
        return refused;
    }
    state.console_seats = console_seats;
    state.console_kinds = console_kinds;
    show_brain_lab_view(viewed);
    match_zoom_ = zoom;
    match_zoom_target_ = zoom_target;
    place_match_view(place[0], place[1]);
    set_brain_lab_paused(true);
    if (tick > match_->state().game.tick) {
        state.run_to = tick;
        state.replaying = true;
    }
    return {};
}

} // namespace oa::app
