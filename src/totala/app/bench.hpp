// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The parts of --bench that hold no game: the view file it reads, the spread
// of the times it measures and the lines it prints them in
// (docs/command-line.md#--bench). Runtime::run_bench (runtime_bench.cpp)
// plays the run.
#pragma once

#include "bench_timers.hpp"
#include "showcase_tour.hpp"

#include "oa/app/shell/battle_bench.hpp"
#include "oa/data/enhanced_mode.hpp"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace oa::app::bench {

/// What a bench view file sets: the run's name, the match, the camera and the
/// span the bench measures. Each member is the value a file that leaves its
/// key out gets.
struct View {
    std::string label;           ///< the run's name in its lines; the file's stem
    std::filesystem::path stage; ///< a stage played into the match; empty for none
    uint16_t players = 2;        ///< the skirmish's players
    /// One-session Enhanced Mode revision, from 1; 0 keeps the launch's choice.
    uint32_t enhanced_revision{};
    /// The feature list, when the file names `enhanced_features`. The same
    /// grammar as `--enhanced-features`: names, or items that each start with
    /// `+` or `-`.
    std::string enhanced_features;
    bool enhanced_features_named{}; ///< the file names `enhanced_features`
    double menu_seconds = 1.0;      ///< seconds on the main menu before SINGLE
    uint32_t warmup_ticks = 600;    ///< the match tick the measured span starts at
    uint32_t warmup_frames{};       ///< rendered warm-up frames after the tick warm-up
    double measure_seconds = 25;    ///< the longest measured span, in seconds
    /// The measured span in match ticks, however long they take, within
    /// measure_seconds; 0 measures for measure_seconds.
    uint32_t measure_ticks{};
    uint32_t measure_frames{};      ///< measured frame limit; 0 uses the time and tick limits
    uint32_t expected_live_units{}; ///< required live population; 0 leaves it unchecked
    uint32_t
        expected_initial_units{}; ///< live population immediately after staging; deaths may follow
    uint32_t expected_initial_per_side{}; ///< initial population of each of the two players
    uint32_t expected_output_width{};  ///< required renderer output pixels; 0 leaves size unchecked
    uint32_t expected_output_height{}; ///< required renderer output rows
    uint32_t display_number{}; ///< one-based SDL display to centre the window on; 0 keeps its place
    bool require_gameplay{};   ///< measure a real unpaused, normally clocked Full presentation
    bool require_paused{};     ///< require a fixed paused world and camera throughout measurement
    double shot_at = 12;       ///< seconds into the span of the SHOT line
    uint32_t shot_ticks{};     ///< ticks into the span of the SHOT line; 0 for shot_at
    double centre_x = 2048;    ///< the map pixel the view centres on, across
    double centre_z = 2048;    ///< and down
    double yaw{};              ///< the camera's turn at the start, in degrees
    double pitch{};            ///< its tilt, in degrees; yaw and pitch 0 is the classic view
    double zoom = 1;           ///< the battlefield's zoom; 0 for the farthest out
    double turn_rate{};        ///< degrees of yaw a second through the span
    /// Match ticks of the span in which the view turns once round, however
    /// long they take; 0 for turn_rate.
    uint32_t turn_ticks{};
    /// The map a Kingdoms bench plays its battle on in its window; empty for
    /// the map --terrain names, drawn with no window.
    std::string map;
    uint32_t units_per_side{}; ///< the units a side of a Kingdoms bench; 0 for its own count
    /// The camera's tour through the span, keyed to its match ticks, from
    /// the file's `tour` lines; empty for the still or turning view the
    /// centre, zoom, yaw, pitch and turn rate set.
    std::vector<ShowcaseKeyframe> tour;
    double hold_after{};      ///< seconds the match plays on after the span
    bool stage_timers = true; ///< whether the stage timers measure
    bool frame_log{};         ///< whether a FRAME line is printed for each frame of the span
    bool plan_work{};         ///< whether model planning work is recorded with the frame log
};

/// Reads a view file's text: one "KEY VALUE" a line; blank lines and lines
/// that begin with # are skipped.
///
/// Every key may be left out. A stage's path is kept as written. A key the
/// bench does not know, a number that does not read, one outside its range
/// and a key given twice are errors. `tour` is the one key given more than
/// once: each is a key of the camera's tour, `TICK cut|move X Z ZOOM YAW
/// PITCH`, read by the showcase tour's parser (parse_camera_tour) by the
/// ticks of the measured span. A tour needs `measure_ticks` and sets the
/// camera alone: centre_x, centre_z, zoom, yaw, pitch, turn_rate,
/// require_paused and require_gameplay are refused beside it.
///
/// @param text the file's text
/// @param[in,out] view the values before the file; those its keys name are
///        replaced
/// @param[out] error what was wrong and on which line, when the text is
///        refused
/// @return true when every line read
[[nodiscard]] bool parse_view(std::string_view text, View& view, std::string& error);

/// Reads a view file. The label is the file's stem unless the file names
/// one, and a stage path that is not absolute is taken from the file's
/// folder.
///
/// @param file the view file
/// @param[out] view what the file sets
/// @param[out] error what was wrong, when the file cannot be read or is refused
/// @return true when the file read
[[nodiscard]] bool read_view(const std::filesystem::path& file, View& view, std::string& error);

/// Resolves a feature list against a revision.
///
/// An absolute list is names separated by commas. A relative list is items
/// that each start with `+` or `-`, applied to `revision`: `+` adds the
/// feature and closes the set, and `-` removes it. Closing must not put a
/// removed feature back. The set must be one this build can play.
///
/// @param text the list
/// @param revision the revision a relative list starts from
/// @param[out] features the resolved set
/// @param[out] error why the list is refused, naming `subject`
/// @param subject the flag or bench key the message names
/// @return true when the list is a set this build plays
[[nodiscard]] bool resolve_feature_list(
    std::string_view text,
    uint32_t revision,
    oa::data::enhanced_mode::FeatureSet& features,
    std::string& error,
    std::string_view subject
);

/// Writes a set as a comma list of feature names, or `-` when it is empty.
///
/// @param features the set
/// @return the names in id order, or `-`
[[nodiscard]] std::string feature_list_text(oa::data::enhanced_mode::FeatureSet features);

/// Checks an optional revision or feature list against Enhanced Mode.
///
/// @param view the requested benchmark setup
/// @param enhanced whether Enhanced Mode is enabled for the launch
/// @param[out] error why the request cannot be used
/// @return true when the file leaves the choice alone, or Enhanced Mode is on
[[nodiscard]] bool validate_rules_request(const View& view, bool enhanced, std::string& error);

/// Checks the started match's choice before a benchmark measures it.
///
/// @param view the requested benchmark setup
/// @param actual the revision and features the match plays
/// @param[out] error why the actual choice cannot be measured
/// @return true when the choice can be played and matches an explicit request
[[nodiscard]] bool validate_started_rules(
    const View& view, const oa::data::enhanced_mode::Choice& actual, std::string& error
);

/// The spread of a measure over the frames of the span, in milliseconds.
struct Spread {
    double least{};
    double mean{};
    double p50{}; ///< the median
    double p95{};
    double p99{};
    double low1{}; ///< the mean of the slowest 1% of the values, at least one
    double most{};
};

/// The native tick boundaries and timed, clock-advancing step calls of one
/// measured frame. Step times are wall nanoseconds from the runtime's existing
/// timer; a step call may advance more than one tick through an extension.
struct SimulationFrame {
    uint32_t tick_before{};
    uint32_t tick_after{};
    uint32_t steps{};
    uint32_t slowest_tick{}; ///< the tick after the first slowest step; valid when steps is nonzero
    uint64_t slowest_ns{};
};

/// Records existing step measurements into one frame on the calling thread.
/// Nested scopes include their steps in the enclosing frame when they end.
/// A frame must not be reused through a different active frame.
class SimulationFrameScope {
  public:

    /// Selects the frame that receives step measurements until this scope ends.
    ///
    /// @param[in,out] frame the frame's initially empty measurements; null disables recording
    explicit SimulationFrameScope(SimulationFrame* frame) noexcept;

    /// Includes this frame's steps in its enclosing frame and restores that recorder.
    ~SimulationFrameScope();

    SimulationFrameScope(const SimulationFrameScope&) = delete;
    SimulationFrameScope& operator=(const SimulationFrameScope&) = delete;

  private:

    SimulationFrame* frame_{};
    SimulationFrame* previous_{};
};

/// Records an already measured, clock-advancing step; does nothing outside
/// a SimulationFrameScope. Equal maxima keep the first step's tick.
///
/// @param tick the native tick after the measured step
/// @param elapsed_ns the step's existing wall measurement, in nanoseconds
void note_simulation_step(uint32_t tick, uint64_t elapsed_ns) noexcept;

/// Returns a separate SIM_FRAME line containing a frame's simulation wall
/// sum, native tick boundaries and wrapped tick delta, timed step count, and
/// slowest step's wall time and ending tick. Zero-step frames have a zero
/// maximum and tick; times are milliseconds to three places.
///
/// @param index the frame's zero-based position in the measured span
/// @param milliseconds the existing simulation wall sum for the frame
/// @param frame its tick boundaries and existing step measurements
/// @return the line, with no newline
[[nodiscard]] std::string
simulation_frame_line(std::size_t index, double milliseconds, const SimulationFrame& frame);

/// Returns the spread of a measure's values. The n-th percentile of N values
/// is the value at position N * n / 100, rounded down and counted from 0, of
/// the values sorted from least to most, or the most when that is past the
/// end. The slowest 1% are the largest ceil(N / 100) values.
///
/// @param values the values, in any order
/// @return the spread; all zero when there are no values
[[nodiscard]] Spread spread(std::span<const double> values);

/// Returns the frames whose values are a spread's slowest 1% (Spread::low1):
/// the largest ceil(N / 100) values, of equal values the later frames'.
///
/// @param values the values, one a frame
/// @return the frames' positions in values, in order
[[nodiscard]] std::vector<std::size_t> slowest_frames(std::span<const double> values);

/// Returns a frame rate for a frame time.
///
/// @param milliseconds the frame's time
/// @return frames a second; 0 for a time of 0
[[nodiscard]] double frames_per_second(double milliseconds);

/// Returns a MEASURE line: "bench: MEASURE NAME min M avg A p50 P p95 P p99 P
/// low1 L max X", the times in milliseconds to two places.
///
/// @param name the measure: frame, work, sim(per frame), draw or present
/// @param values its spread
/// @return the line, with no newline
[[nodiscard]] std::string measure_line(std::string_view name, const Spread& values);

/// Returns a STAGE line: "bench: STAGE NAME MS", the stage's mean
/// milliseconds a frame to two places, its name indented two spaces when it
/// is part of the stage before it.
///
/// @param stage the stage
/// @param milliseconds its time over the span
/// @param frames the frames of the span
/// @return the line, with no newline
[[nodiscard]] std::string
stage_line(bench_timers::Stage stage, double milliseconds, std::size_t frames);

/// Returns all timed stages in display order, one line per stage.
///
/// @param frames number of measured pictures
/// @return the lines, each with a final newline
[[nodiscard]] std::string stage_lines(std::size_t frames);

/// Returns the lines of a battle another game's window played: RESULT, AWAY
/// where there were such frames, PATH, PRESENTED, COPIED, COMBAT, the MEASURE lines,
/// the STAGE lines and COUNTS, as the lines of a bench in this one.
///
/// @param span what the span came to
/// @return the lines, each with its end
[[nodiscard]] std::string battle_span_lines(const BattleBenchSpan& span);

/// Returns a PRESENTED line: how a run's frames were shown.
///
/// @param label the run's name
/// @param offscreen whether no window was shown (--bench-offscreen)
/// @return the line, with no newline
[[nodiscard]] std::string presented_line(std::string_view label, bool offscreen);

/// Returns a COPIED line: the millions of bytes the renderers copied to the
/// graphics card and read back from it since the timers were cleared, a frame.
///
/// @param frames the frames of the span
/// @return the line, with no newline
[[nodiscard]] std::string copied_line(std::size_t frames);

/// Returns a SLOW STAGE line: "bench: SLOW STAGE NAME MS", laid out as a
/// STAGE line, the stage's mean milliseconds over the slowest 1% of frames.
///
/// @param stage the stage
/// @param milliseconds its time over those frames
/// @param frames how many they are
/// @return the line, with no newline
[[nodiscard]] std::string
slow_stage_line(bench_timers::Stage stage, double milliseconds, std::size_t frames);

} // namespace oa::app::bench
