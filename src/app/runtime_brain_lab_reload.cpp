// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Brain Lab's folder watching and reload. Each seat that plays a brain from
// a folder (a Workbench copy among them) is watched: when its files differ
// from those its code was read from, the clock's Reload brain lights up. A
// reload is made between two ticks: the running code's save() is called,
// the folder's code is seated, and start(saved) is called
// (oa::sim::brains::reload_brain). From the first reload on, the match no
// longer repeats from its setup: the clock strip says so, and the report on
// the standard error names each reload. The editor's files are read again
// when another editor changes them, unless they have changes of their own.

#include "oa/app/runtime.hpp"

#include "oa/app/brain_lab.hpp"
#include "oa/app/brain_lab_editor.hpp"
#include "oa/app/brain_seats.hpp"
#include "oa/data/languages/interface_text.hpp"
#include "oa/data/script_host/script_host.hpp"
#include "oa/platform/files.hpp"
#include "oa/sim/brains/seat.hpp"
#include "brain_lab_state.hpp"

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <iostream>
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
    return "the brain could not be seated";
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

void Runtime::stamp_brain_lab_seats() {
    BrainLabState& state = brain_lab_state();
    state.seated_stamps = {};
    state.reload_offered = 0;
    state.reload_asked = 0;
    for (std::size_t seat = 0; seat < state.setup.seats.size() && seat < brain_lab_stream_seats;
         ++seat)
        if (const std::optional<std::filesystem::path> folder = brain_lab_folder_of(seat))
            state.seated_stamps[seat] = brain_lab_folder_stamp(*folder);
    state.watched = std::chrono::steady_clock::now();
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
    std::vector<std::string> files = brain_lab_folder_files(editor.folder, error);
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
    for (std::size_t seat = 0; seat < brain_lab_stream_seats; ++seat)
        if ((asked & (1U << seat)) != 0)
            std::ignore = reload_brain_lab_seat(static_cast<uint8_t>(seat));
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
    const BrainLabFolderStamp stamp = brain_lab_folder_stamp(*folder);
    const std::string id = oa::platform::path_to_utf8(folder->filename());
    const auto refused = [&](std::string_view reason) {
        write_brain_lab_reload(std::cerr, seat + 1, tick, id, {}, "absent", 0, reason);
        state.streams.take_reload(
            seat,
            tick,
            filled(
                filled(lab_word(kNotReloaded), "{tick}", std::to_string(tick)), "{reason}", reason
            ),
            false
        );
        state.seated_stamps[seat] = stamp;
        state.reload_offered = static_cast<BrainLabSeats>(state.reload_offered & ~(1U << seat));
        return false;
    };
    try {
        std::string error;
        const std::optional<InstalledBrain> installed =
            read_installed_brain(folder->parent_path(), id, error);
        if (!installed)
            return refused(error.empty() ? "the brain could not be read" : error);
        const BrainLabSeat& chosen = state.setup.seats[seat];
        BrainSeatChoice choice;
        choice.id = id;
        choice.level = chosen.level;
        choice.options = chosen.options;
        choice.folder = *folder;
        ResolvedSeat resolved;
        if (!resolve_seat(*installed, choice, resolved, error))
            return refused(error.empty() ? "the brain could not be seated" : error);
        std::vector<oa::sim::brains::PackageFile> files;
        std::vector<oa::sim::brains::OptionValue> options;
        std::vector<oa::sim::brains::NetworkFile> networks;
        const oa::sim::brains::SeatSpec spec =
            seat_spec(seat, *installed, resolved, files, options, networks);
        const oa::sim::brains::ReloadOutcome outcome = oa::sim::brains::reload_brain(*match_, spec);
        const bool seated = outcome.seated.result == oa::sim::brains::SeatResult::seated;
        const std::string failure = seated ? std::string() : seat_failure(outcome.seated);
        write_brain_lab_reload(
            std::cerr,
            seat + 1,
            tick,
            installed->manifest.id,
            resolved.version,
            save_word(outcome.saved),
            outcome.saved_bytes,
            failure
        );
        brain_seat_id_[seat] = installed->manifest.id;
        brain_seat_version_[seat] = resolved.version;
        brain_seat_level_[seat] = resolved.level;
        state.reloads.push_back({seat, tick});
        state.seated_stamps[seat] = stamp;
        state.reload_offered = static_cast<BrainLabSeats>(state.reload_offered & ~(1U << seat));
        try {
            brain_logs_[seat].line(
                tick,
                "reloaded " + resolved.version + ", save " + std::string(save_word(outcome.saved))
            );
        } catch (const std::exception&) {
            // The seat's log is a note; the reload stands without it.
        }
        if (seated) {
            brain_seat_stopped_[seat] = false;
            brain_stop_tick_[seat] = 0;
            brain_stop_text_[seat].clear();
            state.streams.take_reload(
                seat, tick, filled(lab_word(kReloadedAt), "{tick}", std::to_string(tick)), true
            );
            return true;
        }
        // The new code did not take the seat: the built-in player plays it,
        // and its mistake shows as a stop, whose source a click opens.
        state.streams.take_reload(
            seat,
            tick,
            filled(
                filled(lab_word(kNotReloaded), "{tick}", std::to_string(tick)), "{reason}", failure
            ),
            false
        );
        if (outcome.seated.error.kind != oa::data::script_host::ErrorKind::none)
            brain_lab_take_stop(seat, tick, outcome.seated.error);
        report_unseated_brain(seat, installed->manifest.name, outcome.seated);
        brain_seat_stopped_[seat] = true;
        brain_stop_tick_[seat] = tick;
        brain_stop_text_[seat] = failure;
        return false;
    } catch (const std::exception& failure) {
        return refused(failure.what());
    }
}

} // namespace oa::app
