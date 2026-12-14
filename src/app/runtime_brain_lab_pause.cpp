// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// brain.debug.pause in a windowed Brain Lab match. A brain's call writes a
// `debug pause` line to its brain log, which the streams read as the turn
// ends; nothing in the match reads it. At the tick's end the app takes the
// calls: the match pauses there, the steps left in the frame or in a run
// to a tick are not played, and on the next frame the editor opens at the
// first call's line with every call of that tick listed over its text.
// The person's Ignore pauses, kept in the preferences, runs past every
// call, and a replay to a tick runs past the calls it meets again; either
// way each call keeps its console line. Pausing is the clock's own pause,
// which the match plays the same with or without. An error that suspended
// a brain (runtime_brain_lab_suspend.cpp) opens the editor the same way, at
// its line, before the pauses of its tick.

#include "oa/app/runtime.hpp"

#include "oa/app/brain_lab_editor.hpp"
#include "oa/app/brain_lab_streams.hpp"
#include "brain_lab_state.hpp"

#include <cstdint>
#include <exception>
#include <iostream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace oa::app {
namespace {

/// The preference that keeps Ignore pauses: `1` while it is ticked.
constexpr std::string_view kIgnorePreference = "open-annihilation.brain-lab.ignore-pauses";

constexpr std::string_view kPausedAt = "Paused at tick {tick} by brain.debug.pause";
/// The same, with the call's message.
constexpr std::string_view kPausedAtSaying =
    "Paused at tick {tick} by brain.debug.pause: {message}";

/// Writes a call's place and message for the report on the standard error.
///
/// @param pause the call
/// @return `<path>:<line>`, and the message after a space when it has one
std::string pause_place(const BrainLabPause& pause) {
    std::string text = pause.path + ":" + std::to_string(pause.line);
    if (!pause.message.empty())
        text += " " + pause.message;
    return text;
}

} // namespace

void Runtime::note_brain_lab_pauses() {
    if (!brain_lab_running() || !brain_lab_->collecting)
        return;
    BrainLabState& state = *brain_lab_;
    const uint32_t tick = match_->state().game.tick;
    // The calls listed over the editor's text describe the tick they
    // stopped; once the match moves on they go.
    BrainLabEditor& editor = state.editor;
    if (!editor.pauses.empty() && tick > editor.pauses.front().tick) {
        editor.pauses.clear();
        editor.pauses_dropped = 0;
        ++editor.revision;
    }
    if (!editor.errors.empty() && tick > editor.errors.front().tick) {
        editor.errors.clear();
        editor.error_chosen = 0;
        ++editor.revision;
    }
    uint32_t dropped = 0;
    std::vector<BrainLabPause> pauses = state.streams.take_pauses(dropped);
    if (pauses.empty())
        return;
    // A replay runs to its tick past the calls it meets again, and Ignore
    // pauses past every call; their console lines stay.
    const bool replayed = state.replaying;
    if (replayed || brain_lab_ignores_pauses()) {
        state.pauses_passed += pauses.size() + dropped;
        if (!replayed)
            for (const BrainLabPause& pause : pauses)
                std::cerr << "brain lab: ran past a pause of seat " << pause.seat + 1 << " at tick "
                          << pause.tick << ": " << pause_place(pause) << '\n';
        return;
    }
    for (const BrainLabPause& pause : pauses)
        std::cerr << "brain lab: pause of seat " << pause.seat + 1 << " at tick " << pause.tick
                  << ": " << pause_place(pause) << '\n';
    // The clock's own pause, which also ends a run to a tick.
    set_brain_lab_paused(true);
    state.pause_stopped = true;
    ++state.pause_stops;
    state.pauses_due = std::move(pauses);
    state.pauses_due_dropped = dropped;
}

bool Runtime::take_brain_lab_stop() noexcept {
    return brain_lab_ != nullptr && std::exchange(brain_lab_->pause_stopped, false);
}

void Runtime::show_brain_lab_pauses() {
    if (!brain_lab_running() ||
        (brain_lab_->pauses_due.empty() && brain_lab_->suspends_due.empty()))
        return;
    BrainLabState& state = *brain_lab_;
    std::vector<BrainLabPause> pauses = std::exchange(state.pauses_due, {});
    const uint32_t dropped = std::exchange(state.pauses_due_dropped, 0);
    std::vector<BrainLabSuspend> errors = std::exchange(state.suspends_due, {});
    BrainLabEditor& editor = state.editor;
    // The errors are listed whatever the editor does, for its choices.
    if (!errors.empty()) {
        editor.errors = errors;
        editor.error_chosen = 0;
        ++editor.revision;
    }
    // The editor opens at the first error's line, shown again if it was
    // collapsed; else at the first call's line; without a line, on the
    // seat's brain.
    bool opened = false;
    uint8_t seat = 0;
    if (!errors.empty()) {
        const BrainLabSuspend& first = errors.front();
        seat = first.seat;
        bool& collapsed =
            state.panel_memory
                .collapsed[static_cast<std::size_t>(brain_lab_panels::LabPanel::editor)];
        if (collapsed) {
            collapsed = false;
            ++state.panel_memory_revision;
            remember_brain_lab_panels();
        }
        opened = open_brain_lab_source(first.seat, first.path, first.line);
    } else {
        const BrainLabPause& first = pauses.front();
        seat = first.seat;
        if (first.line > 0 && first.path != "?")
            opened = open_brain_lab_source(first.seat, first.path, first.line);
    }
    if (!opened && !brain_lab_editor_shown())
        opened = open_brain_lab_editor(seat);
    if (!brain_lab_editor_shown())
        return;
    editor.pauses = std::move(pauses);
    editor.pauses_dropped = dropped;
    // The keys stay with the match: its own keys step and resume it.
    editor.focused = false;
    editor.find_focused = false;
    if (!errors.empty()) {
        editor.status = brain_lab_stopped_by(errors.front());
        editor.status_mistake = true;
        brain_lab_centre_caret(editor);
    } else {
        const BrainLabPause& first = editor.pauses.front();
        editor.status = brain_lab_word(
            first.message.empty() ? kPausedAt : kPausedAtSaying,
            {{"tick", std::to_string(first.tick)}, {"message", first.message}}
        );
        editor.status_mistake = false;
        // The listed calls take rows over the text: the line goes to the
        // middle of the rows left.
        if (first.line > 0)
            brain_lab_centre_caret(editor);
    }
    ++editor.revision;
}

bool Runtime::brain_lab_ignores_pauses() {
    if (brain_lab_ == nullptr)
        return false;
    BrainLabState& state = *brain_lab_;
    if (!state.ignore_pauses_read) {
        state.ignore_pauses_read = true;
        const auto kept = preference_values_.find(std::string(kIgnorePreference));
        state.ignore_pauses = kept != preference_values_.end() && kept->second == "1";
    }
    return state.ignore_pauses;
}

void Runtime::ignore_brain_lab_pauses(bool ignored) {
    BrainLabState& state = brain_lab_state();
    state.ignore_pauses_read = true;
    state.ignore_pauses = ignored;
    const std::string key(kIgnorePreference);
    try {
        const auto kept = preference_values_.find(key);
        if (!ignored) {
            if (kept == preference_values_.end())
                return;
            preference_values_.erase(kept);
        } else {
            if (kept != preference_values_.end() && kept->second == "1")
                return;
            preference_values_[key] = "1";
        }
        preferences_dirty_ = true;
        save_preferences();
    } catch (const std::exception& error) {
        std::cerr << "open-annihilation: brain lab: Ignore pauses could not be kept: "
                  << error.what() << '\n';
    }
}

} // namespace oa::app
