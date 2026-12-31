// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Brain Lab's folder watching and reload. Each seat that plays a brain from
// a folder (a Workbench copy among them) is watched: when its files differ
// from those its code was read from, the clock's Reload brain lights up. A
// reload is made between two ticks: the running code's save() is called,
// the folder's code is seated, and start(saved) is called
// (BrainLabHooks::reseat). Code that cannot be read, or whose
// manifest no longer offers the seat's level or options, is not reloaded:
// the old code plays on, and the match is as it was. New code that does not
// load, or whose fits or start fails, leaves the seat to the built-in player.
// From the first reload on, the match no longer repeats from its setup: the
// clock strip says so, and the report on the standard error names each
// reload. The editor's files are read again when another editor changes
// them, unless they have changes of their own.
//
// Replay to here plays the match again from tick 0 to a tick: the seed it
// played, the code each seat started with, kept as it was read, and each
// reload made again at its tick with the code it seated. Brains repeat
// themselves on one machine, so the replay reaches the same state. The
// person's camera, seat view and console filters stay as they were, and
// Reload brain lights up only for files changed since the last reload: a
// replay seats older code, but the folders are compared with the code the
// person last loaded.

#include "oa/app/brain_lab_desk.hpp"

#include "oa/app/brain_lab.hpp"
#include "oa/app/brain_lab/editor.hpp"
#include "oa/app/brain_package.hpp"
#include "oa/data/languages/interface_text.hpp"
#include "oa/data/script_host/script_host.hpp"
#include "oa/platform/files.hpp"
#include "oa/sim/brains/seat.hpp"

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

} // namespace

std::optional<std::filesystem::path> BrainLabDesk::folder_of(std::size_t seat) const {
    if (seat >= state_.setup.seats.size())
        return std::nullopt;
    const std::string& brain = state_.setup.seats[seat].brain;
    if (!brain_lab_seat_folder(brain))
        return std::nullopt;
    return oa::platform::path_from_utf8(brain);
}

void BrainLabDesk::stamp_seats(bool replay) {
    state_.reload_offered = 0;
    state_.reload_asked = 0;
    state_.reloads_made = 0;
    state_.watched = std::chrono::steady_clock::now();
    // A replay plays the code the match started with and makes its reloads
    // again at their ticks. The folders are still compared with the code
    // the person last loaded, at the start or the last reload made, so a
    // replay offers no reload for files that have not changed since.
    if (replay)
        return;
    state_.seated_stamps = {};
    state_.started_packages = {};
    for (std::size_t seat = 0; seat < state_.setup.seats.size() && seat < brain_lab_stream_seats;
         ++seat) {
        if (const std::optional<std::filesystem::path> folder = folder_of(seat))
            state_.seated_stamps[seat] = brain_lab_folder_stamp(*folder);
        state_.started_packages[seat] = hooks_.package(hooks_.context, static_cast<uint8_t>(seat));
    }
    state_.started_stamps = state_.seated_stamps;
    state_.started_seed = hooks_.seed(hooks_.context);
    state_.reloads.clear();
}

void BrainLabDesk::watch_folders(bool now) {
    if (!running())
        return;
    const auto at = std::chrono::steady_clock::now();
    if (!now && at - state_.watched < kWatchEvery)
        return;
    state_.watched = at;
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
    for (std::size_t seat = 0; seat < state_.setup.seats.size() && seat < brain_lab_stream_seats;
         ++seat) {
        const std::optional<std::filesystem::path> folder = folder_of(seat);
        if (folder && stamp_of(*folder) != state_.seated_stamps[seat])
            offered = static_cast<BrainLabSeats>(offered | (1U << seat));
    }
    state_.reload_offered = offered;

    // The editor's files changed in another editor come in, unless they
    // have changes of their own.
    BrainLabEditor& editor = state_.editor;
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

bool BrainLabDesk::ask_reload() {
    if (!running())
        return false;
    watch_folders(true);
    if (state_.reload_offered == 0)
        return false;
    state_.reload_asked = static_cast<BrainLabSeats>(state_.reload_asked | state_.reload_offered);
    return true;
}

void BrainLabDesk::apply_reloads() {
    if (!running() || state_.reload_asked == 0)
        return;
    const BrainLabSeats asked = state_.reload_asked;
    state_.reload_asked = 0;
    for (std::size_t seat = 0; seat < brain_lab_stream_seats; ++seat)
        if ((asked & (1U << seat)) != 0)
            std::ignore = reload_seat(static_cast<uint8_t>(seat));
}

bool BrainLabDesk::reload_seat(uint8_t seat) {
    if (!running() || seat >= state_.setup.seats.size())
        return false;
    const std::optional<std::filesystem::path> folder = folder_of(seat);
    if (!folder)
        return false;
    const uint32_t tick = hooks_.tick(hooks_.context);
    // The folder as it is when its code is read: a later change offers
    // another reload.
    BrainLabMadeReload made;
    made.reload = {seat, tick};
    made.seat = state_.setup.seats[seat];
    made.stamp = brain_lab_folder_stamp(*folder);
    made.classic_calls =
        hooks_.classic_copy != nullptr && hooks_.classic_copy(hooks_.context, *folder);
    const std::string id = oa::platform::path_to_utf8(folder->filename());
    std::string error;
    try {
        std::optional<InstalledBrain> installed = hooks_.read_brain(hooks_.context, *folder, error);
        // A manifest that no longer offers the seat's level or options is
        // no more use to the seat than one that cannot be read.
        ResolvedSeat resolved;
        if (!installed) {
            if (error.empty())
                error = lab_word(kNotRead);
        } else if (!hooks_.resolve(hooks_.context, *installed, made.seat, resolved, error)) {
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
        state_.streams.take_reload(
            seat,
            tick,
            filled(
                filled(lab_word(kNotReloaded), "{tick}", std::to_string(tick)), "{reason}", error
            ),
            false
        );
        state_.seated_stamps[seat] = made.stamp;
        state_.reload_offered = static_cast<BrainLabSeats>(state_.reload_offered & ~(1U << seat));
        return false;
    }
    // A reload made now replaces the reloads a replay had still to make:
    // the match goes on from here another way. Its folder is the one later
    // changes are compared with.
    state_.reloads.resize(state_.reloads_made);
    state_.reloads.push_back(made);
    state_.reloads_made = state_.reloads.size();
    state_.seated_stamps[seat] = made.stamp;
    state_.reload_offered = static_cast<BrainLabSeats>(state_.reload_offered & ~(1U << seat));
    return make_reload(state_.reloads.back());
}

bool BrainLabDesk::make_reload(const BrainLabMadeReload& made) {
    const uint8_t seat = made.reload.seat;
    const uint32_t tick = made.reload.tick;
    const InstalledBrain& installed = *made.package;
    std::string error;
    ResolvedSeat resolved;
    BrainLabReseated outcome;
    bool asked = false; // the match was asked to seat the code
    try {
        // reload_seat resolved the seat before it kept the reload,
        // and a replay makes it again with the same code and seat.
        if (!hooks_.resolve(hooks_.context, installed, made.seat, resolved, error)) {
            outcome.failure = error.empty() ? lab_word(brain_lab_not_seated) : error;
        } else {
            asked = true;
            outcome = hooks_.reseat(hooks_.context, seat, installed, resolved, made.classic_calls);
        }
    } catch (const std::exception& thrown) {
        outcome.failure = thrown.what();
    }
    const std::string& failure = outcome.failure;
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
    // Code refused before the old seat was closed leaves the seat as it was:
    // the old code, or the built-in player after a stop, plays on.
    if (!failure.empty() && (!asked || outcome.playing)) {
        state_.streams.take_reload(seat, tick, not_reloaded, false);
        return false;
    }
    if (hooks_.reseated != nullptr)
        hooks_.reseated(hooks_.context, seat, installed, resolved, outcome);
    if (failure.empty()) {
        state_.streams.take_reload(
            seat, tick, filled(lab_word(kReloadedAt), "{tick}", std::to_string(tick)), true
        );
        return true;
    }
    // The new code did not take the seat: the built-in player plays it, and
    // its mistake shows as a stop, whose source a click opens.
    state_.streams.take_reload(seat, tick, not_reloaded, false);
    if (outcome.error.kind != oa::data::script_host::ErrorKind::none)
        take_brain_stop(seat, tick, outcome.error);
    return false;
}

void BrainLabDesk::replay_reloads() {
    if (!running())
        return;
    const uint32_t tick = hooks_.tick(hooks_.context);
    while (state_.reloads_made < state_.reloads.size() &&
           state_.reloads[state_.reloads_made].reload.tick <= tick) {
        const BrainLabMadeReload& made = state_.reloads[state_.reloads_made];
        ++state_.reloads_made;
        std::ignore = make_reload(made);
    }
}

std::vector<BrainLabReload> BrainLabDesk::reloads_made() const {
    std::vector<BrainLabReload> made;
    for (std::size_t index = 0; index < state_.reloads_made && index < state_.reloads.size();
         ++index)
        made.push_back(state_.reloads[index].reload);
    return made;
}

std::string BrainLabDesk::replay_to(uint32_t tick) {
    if (!running())
        return "no Brain Lab match runs";
    // The match is played again as it was: its seed, the code each seat
    // started with, and its reloads at their ticks. The setup stays as the
    // person has it, for a Restart, and so do the camera, the seat's view
    // and the console's filters.
    const BrainLabSetup kept = state_.setup;
    BrainLabSetup played = state_.setup;
    played.seed = state_.started_seed;
    const BrainLabSeats console_seats = state_.console_seats;
    const BrainLabKinds console_kinds = state_.console_kinds;
    std::cerr << "brain lab: replay to tick " << tick << '\n';
    const std::string refused = hooks_.start_again(hooks_.context, played, true);
    state_.setup = kept;
    ++state_.replays;
    if (!refused.empty()) {
        hooks_.refuse(hooks_.context, refused);
        return refused;
    }
    state_.console_seats = console_seats;
    state_.console_kinds = console_kinds;
    set_paused(true);
    if (tick > hooks_.tick(hooks_.context)) {
        state_.run_to = tick;
        state_.replaying = true;
    }
    return {};
}

void BrainLabDesk::restart() {
    const BrainLabSetup setup = state_.setup;
    const std::string refused = hooks_.start_again(hooks_.context, setup, false);
    if (!refused.empty())
        hooks_.refuse(hooks_.context, refused);
}

} // namespace oa::app
