// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What Brain Lab keeps between frames, shared by the match
// (runtime_brain_lab.cpp) and its setup screen (runtime_brain_lab_screen.cpp).
#pragma once

#include "oa/app/brain_lab.hpp"
#include "oa/app/brain_lab_editor.hpp"
#include "oa/app/brain_lab_inspector.hpp"
#include "oa/app/brain_lab_panels.hpp"
#include "oa/app/brain_lab_streams.hpp"
#include "oa/app/brain_seats.hpp"
#include "oa/app/runtime.hpp"
#include "oa/ui/brain_picker/model.hpp"

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace oa::app {

/// A brain the picker handed back for a seat of the setup screen.
struct BrainLabPicked {
    /// The seat, from 0.
    std::size_t seat{};
    /// The brain, its level and its options; an empty brain is the built-in player.
    oa::ui::brain_picker::Choice choice{};
    /// The choice goes on every seat.
    bool every_seat{};
};

/// One reload a Brain Lab match made: when, the code it seated, the
/// setup's seat that code was read for, and its folder as it was read.
struct BrainLabMadeReload {
    BrainLabReload reload{};                         ///< the seat and the tick
    std::shared_ptr<const InstalledBrain> package{}; ///< the code seated
    BrainLabSeat seat{};                             ///< its level and options
    BrainLabFolderStamp stamp{};                     ///< the folder as it was read
    /// The code is a Workbench copy of Classic, given Classic's calls.
    bool classic_calls{};
};

/// What was chosen for a brain an error suspended in a Brain Lab match.
enum class BrainLabChoiceKind : uint8_t {
    continued, ///< it played on with its code (Continue, or the match moving on)
    reloaded,  ///< its code was reloaded and it played on (Reload and continue)
    engine,    ///< the engine played its seat on (Let the engine play, or Stop on errors off)
};

/// One choice made for a brain whose turn failed in a Brain Lab match: a
/// replay makes it again when it meets the same error.
struct BrainLabChoice {
    uint8_t seat{};            ///< the seat, from 0
    uint32_t tick{};           ///< the tick of the turn that failed
    BrainLabChoiceKind kind{}; ///< what was chosen
    /// The person chose, at a suspend; false for a seat Stop on errors off
    /// handed to the engine at once.
    bool asked{};
};

/// What Brain Lab keeps between frames.
struct Runtime::BrainLabState {
    /// The setup of the match running, or of the last one started or set up.
    BrainLabSetup setup{};
    /// True once `setup` holds one: the setup screen opens on it.
    bool has_setup{};
    /// A setup that starts once the main menu shows and stays: the command
    /// line's, or the one the setup screen's START asked for.
    std::optional<BrainLabSetup> due{};
    /// Frames in a row the main menu has shown while a setup is due.
    uint32_t menu_frames{};
    /// The match on screen is a Brain Lab match.
    bool running{};
    /// Its end has been reported.
    bool ended{};
    /// The command line's setup has been read.
    bool option_taken{};
    /// Why the command line's setup cannot be read, told once the main menu
    /// is free. Empty when there is nothing to tell.
    std::string refusal{};
    /// What the brain picker handed back, until the setup screen takes it.
    std::optional<BrainLabPicked> picked{};
    /// The map the map browser handed back, until the setup screen takes it.
    std::optional<std::string> picked_map{};

    // A windowed match's streams and panels (runtime_brain_lab_panels.cpp).

    /// Every seat's lines, samples, timeline and marks.
    BrainLabStreams streams{};
    /// The windowed match being built or played hands its seats' prints,
    /// stops and brain log to `streams`, and samples each seat each tick.
    bool collecting{};
    /// Each seat's instruction total at its last sample.
    std::array<uint64_t, brain_lab_stream_seats> instructions_seen{};
    /// Each seat's refused orders at its last sample, by reason: not its
    /// own, dead, not seen, not buildable, over the limit, by the match.
    std::array<std::array<uint64_t, 6>, brain_lab_stream_seats> refusals_seen{};
    /// The panels show. Brain Lab's panels key hides and shows them.
    bool panels_shown{true};
    /// How the person left the panels: which are collapsed, the dock's
    /// height and split, the inspector's place and size, its collapsed
    /// parts. Read from the preferences once, and kept there as it changes.
    brain_lab_panels::Memory panel_memory{};
    /// panel_memory has been read from the preferences.
    bool panel_memory_read{};
    /// Changes whenever panel_memory does.
    uint64_t panel_memory_revision{};
    /// The battlefield's rows the panels cover at its top and its bottom,
    /// in the panels' points, and the panels' scale in percent: the message
    /// log keeps clear of them.
    int32_t panel_top_points{};
    int32_t panel_bottom_points{};
    int32_t panel_scale_percent{100};
    /// The battlefield shows what the brains draw with brain.debug, for the
    /// seats the console shows. Brain Lab's drawing key hides and shows it.
    bool drawing_shown{true};
    /// The seats the console shows.
    BrainLabSeats console_seats{brain_lab_every_seat};
    /// The kinds of line the console shows.
    BrainLabKinds console_kinds{brain_lab_shown_kinds};
    /// The number of the console's bottom line while it is scrolled back;
    /// 0 follows the newest line.
    uint64_t console_anchor{};
    /// The digits typed into the run-to field.
    std::string run_to_text{};
    /// The run-to field takes the keys.
    bool run_to_focused{};
    /// The run-to field's digits are selected, as it took the keys: the
    /// first digit typed replaces them, and Backspace clears them.
    bool run_to_selected{};
    /// The tick a run is heading for; empty while none runs.
    std::optional<uint32_t> run_to{};
    /// Why the last run to a tick did not start, until another starts.
    std::string run_refusal{};

    // The unit inspector (runtime_brain_lab_inspector.cpp).

    /// The unit the inspector shows, by its slot; 0 while none is.
    uint16_t inspected{};
    /// The inspected unit as the click or the last tick's end left it.
    BrainLabUnit inspection{};
    /// Changes whenever the inspector opens, closes or reads its unit again.
    uint64_t inspection_revision{};
    /// The inspector's rows scrolled out above its top.
    std::size_t inspector_skip{};

    // The editor (runtime_brain_lab_editor.cpp).

    /// The brain's folder the editor shows, its files and the files
    /// opened. Kept across a Restart, as the panels' state is.
    BrainLabEditor editor{};

    // Watching and reload (runtime_brain_lab_reload.cpp).

    /// Each seat's brain folder as it was when the seat's code was read, at
    /// the match's start or its last reload; empty for a seat that plays
    /// the built-in player or an installed brain.
    std::array<BrainLabFolderStamp, brain_lab_stream_seats> seated_stamps{};
    /// The seats whose folder changed since their code was read: what
    /// Reload brain reloads.
    BrainLabSeats reload_offered{};
    /// The seats Reload brain asked for, reloaded before the next tick.
    BrainLabSeats reload_asked{};
    /// When the folders were last looked at.
    std::chrono::steady_clock::time_point watched{};
    /// The match's reloads in the order of their ticks, each with the code
    /// it seated. Those before `reloads_made` have been made in the match on
    /// screen; a replay makes the others again as it reaches their ticks.
    /// From the first one made on, the match no longer repeats from its
    /// setup.
    std::vector<BrainLabMadeReload> reloads{};
    /// How many of `reloads` the match on screen has made.
    std::size_t reloads_made{};

    // Replay to here (runtime_brain_lab_reload.cpp).

    /// The code each seat started the match with, as it was read: what a
    /// replay plays. Null for the built-in player.
    std::array<std::shared_ptr<const InstalledBrain>, brain_lab_stream_seats> started_packages{};
    /// Each seat's folder as that code was read.
    std::array<BrainLabFolderStamp, brain_lab_stream_seats> started_stamps{};
    /// The seed the match played.
    uint32_t started_seed{};
    /// The match on screen replays the match before it, up to the tick a
    /// run is heading for.
    bool replaying{};
    /// The tick a replay was asked to stop at, played from the next frame:
    /// a press on the panels asks for it, and the panels go with the match.
    std::optional<uint32_t> replay_due{};
    /// How many replays the Brain Lab has played, for automation.
    uint32_t replays{};

    // brain.debug.pause (runtime_brain_lab_pause.cpp).

    /// Brain Lab runs past every brain.debug.pause: the clock strip's
    /// Ignore pauses, which the debugger's breakpoints will share. Read from
    /// the preferences once (`ignore_pauses_read`), and kept there as it
    /// changes.
    bool ignore_pauses{};
    bool ignore_pauses_read{}; ///< `ignore_pauses` has been read from the preferences
    /// A brain.debug.pause stopped the match during a step: the steps left
    /// in the frame or the run are not played.
    bool pause_stopped{};
    /// The calls that stopped the match, until the next frame opens the
    /// editor on them, and how many more those turns left out.
    std::vector<BrainLabPause> pauses_due{};
    uint32_t pauses_due_dropped{};
    /// The calls the match has run past, ignored or replayed, for automation.
    uint64_t pauses_passed{};
    /// How many times a call has stopped the match, for automation.
    uint32_t pause_stops{};

    // Stop on errors (runtime_brain_lab_suspend.cpp).

    /// An error suspends its brain for the person to choose, instead of
    /// handing its seat to the engine: the clock strip's Stop on errors.
    /// Read from the preferences once (`stop_on_errors_read`), and kept
    /// there as it changes.
    bool stop_on_errors{true};
    bool stop_on_errors_read{}; ///< `stop_on_errors` has been read from the preferences
    /// The errors that suspended brains this tick, until the tick's end
    /// pauses the match and the next frame opens the editor on them.
    std::vector<BrainLabSuspend> suspends_due{};
    /// The seats whose stop lines a suspend wrote: their stop, should the
    /// engine take them, writes no lines again.
    BrainLabSeats suspend_written{};
    /// The choices made for failed turns, in the order of their ticks.
    /// Those before `choices_made` have been made in the match on screen; a
    /// replay, and the match played on from one, makes the others again as
    /// it meets the same errors.
    std::vector<BrainLabChoice> choices{};
    /// How many of `choices` the match on screen has met.
    std::size_t choices_made{};
    /// How many times an error has stopped the match, for automation.
    uint32_t suspend_stops{};
    /// How many suspends a replay, or the match played on from one, ran
    /// past with the choice made before, for automation.
    uint64_t suspends_passed{};
    /// What the last reload said in the console: "Reloaded at tick …" or
    /// "Not reloaded at tick …: …".
    std::string reload_said{};
};

/// One field of a word: its name between braces and its value.
struct BrainLabField {
    std::string_view name{};  ///< such as "tick", for `{tick}`
    std::string_view value{}; ///< what takes its place
};

/// Returns one of the interface's words in the language shown, each of its
/// fields replaced by its value (the first place each is named).
///
/// @param english the word, in English
/// @param fields its fields
/// @return the word
[[nodiscard]] std::string
brain_lab_word(std::string_view english, std::initializer_list<BrainLabField> fields = {});

/// Returns the editor's status line for an error that suspended a brain, in
/// the language shown: "Stopped at tick 40 by an error: brain.lua:14: …".
///
/// @param error the error
/// @return the line
[[nodiscard]] std::string brain_lab_stopped_by(const BrainLabSuspend& error);

/// Why a seat's brain did not take its seat when nothing more is known, in
/// English: a reason in a refusal, and in "Not reloaded at tick {tick}: {reason}".
inline constexpr std::string_view brain_lab_not_seated = "the brain could not be seated";

} // namespace oa::app
