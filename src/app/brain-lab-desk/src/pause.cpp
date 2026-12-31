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
// way each call keeps its console line. A brain that stops, because its
// script raised an error or ran too long, pauses the match the same way,
// before the built-in player plays on in its seat; Resume lets the match
// run on. Pausing is the clock's own pause,
// which the match plays the same with or without.

#include "oa/app/brain_lab_desk.hpp"

#include "oa/app/brain_lab/editor.hpp"
#include "oa/app/brain_lab/streams.hpp"

#include <cstdint>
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
/// The status line when a brain stopped, which is also a pause.
constexpr std::string_view kPausedAtStop = "Paused at tick {tick}: seat {seat} stopped: {message}";

/// Writes a call's place and message for the report on the standard error.
///
/// @param pause the call
/// @return `<path>:<line>`, and the message after a space when it has one
std::string pause_place(const BrainLabPause& pause) {
    std::string text = pause.stopped ? "stopped: " : "";
    text += pause.path + ":" + std::to_string(pause.line);
    if (!pause.message.empty())
        text += " " + pause.message;
    return text;
}

} // namespace

void BrainLabDesk::note_pauses() {
    if (!running() || !state_.collecting)
        return;
    const uint32_t tick = hooks_.tick(hooks_.context);
    // The calls listed over the editor's text describe the tick they
    // stopped; once the match moves on they go.
    BrainLabEditor& editor = state_.editor;
    if (!editor.pauses.empty() && tick > editor.pauses.front().tick) {
        editor.pauses.clear();
        editor.pauses_dropped = 0;
        ++editor.revision;
    }
    uint32_t dropped = 0;
    std::vector<BrainLabPause> pauses = state_.streams.take_pauses(dropped);
    if (pauses.empty())
        return;
    // A replay runs to its tick past the calls it meets again, and Ignore
    // pauses past every call; their console lines stay.
    const bool replayed = state_.replaying;
    if (replayed || ignores_pauses()) {
        state_.pauses_passed += pauses.size() + dropped;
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
    set_paused(true);
    state_.pause_stopped = true;
    ++state_.pause_stops;
    state_.pauses_due = std::move(pauses);
    state_.pauses_due_dropped = dropped;
}

bool BrainLabDesk::take_stop() noexcept {
    return std::exchange(state_.pause_stopped, false);
}

void BrainLabDesk::show_pauses() {
    if (!running() || state_.pauses_due.empty())
        return;
    std::vector<BrainLabPause> pauses = std::exchange(state_.pauses_due, {});
    const uint32_t dropped = std::exchange(state_.pauses_due_dropped, 0);
    const BrainLabPause first = pauses.front();
    // The editor opens at the first call's line; without a line, on the
    // seat's brain.
    bool opened = false;
    if (first.line > 0 && first.path != "?")
        opened = open_source(first.seat, first.path, first.line);
    if (!opened && !editor_shown())
        opened = open_editor(first.seat);
    if (!editor_shown())
        return;
    BrainLabEditor& editor = state_.editor;
    editor.pauses = std::move(pauses);
    editor.pauses_dropped = dropped;
    // The keys stay with the match: its own keys step and resume it.
    editor.focused = false;
    editor.find_focused = false;
    editor.status = brain_lab_word(
        first.stopped ? kPausedAtStop : (first.message.empty() ? kPausedAt : kPausedAtSaying),
        {{"tick", std::to_string(first.tick)},
         {"seat", std::to_string(first.seat + 1)},
         {"message", first.message}}
    );
    editor.status_mistake = false;
    // The listed calls take rows over the text: the line goes to the
    // middle of the rows left.
    if (first.line > 0)
        brain_lab_centre_caret(editor);
    ++editor.revision;
}

bool BrainLabDesk::ignores_pauses() {
    if (!state_.ignore_pauses_read) {
        state_.ignore_pauses_read = true;
        state_.ignore_pauses = hooks_.preference(hooks_.context, kIgnorePreference) == "1";
    }
    return state_.ignore_pauses;
}

void BrainLabDesk::ignore_pauses(bool ignored) {
    state_.ignore_pauses_read = true;
    state_.ignore_pauses = ignored;
    keep(kIgnorePreference, ignored ? "1" : "", "Ignore pauses");
}

} // namespace oa::app
